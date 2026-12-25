#ifndef YAN_OS_SHELL_H
#define YAN_OS_SHELL_H

#include "note_metadata.h"
#include "note_relations.h"
#include "note_blocks.h"
#include "note_images.h"
#include "search.h"
#include "search_terms.h"
#include "yanfs.h"

#include <stdbool.h>
#include <stdint.h>

/* Terminal command execution layer.
 *
 * This file fixes the dispatcher side of 0022: one caller-supplied line of
 * raw bytes in, command output out, and a small result enum that tells the
 * caller whether to keep running, stop healthily, or stop because the
 * filesystem or the output channel can no longer be trusted. 0024 extends the
 * command set with the two-name `mv OLD NEW` and `cp SRC DEST`. 0025 adds the
 * `grep` front end: the shell parses the pattern and formats results, and the
 * literal byte search itself comes from the injected unified Search facade.
 * 0026 adds the `search`, `rebuild` and `index status|clear` front ends over a
 * second, independent term facade.
 *
 * 0028 adds an optional relation binding behind yan_shell_bind_relations; the
 * relation service itself is the independent os/note_relations.h object, so the
 * shell never walks the filesystem or ranks candidates by itself.
 * 0032 adds the optional block navigation binding over os/note_blocks.h;
 * parsing file bodies and resolving addresses remain in that service.
 *
 * The layer performs no Host I/O of its own. Every produced byte goes through
 * the borrowed YanShellOutput callback; every file operation goes through a
 * borrowed YanFs; every grep query goes through a borrowed YanSearch; every
 * term query and index management call goes through a borrowed YanSearchTerms.
 * A YanShell therefore owns neither the device, the terminal, the search
 * backend nor the filesystem, and it is usable from the Guest as well as from a
 * native test. This header deliberately includes search.h and search_terms.h,
 * never search_linear.h or search_terms_index.h: the shell must not
 * instantiate, select or enumerate a backend.
 *
 * Lifetime and stack: a YanShell is long-lived (static storage or a
 * caller-owned object). Its 256-byte scratch is the fixed read chunk of cat,
 * and nothing in the layer copies a 1024-byte line or a 4096-byte filesystem
 * block onto the stack, so the 4 KiB task stack of 0019 stays untouched.
 *
 * Concurrency: yan_shell_execute is not reentrant. It marks the instance busy
 * for the whole call, so a reentrant call made from inside the output callback
 * or from inside a filesystem block callback returns YAN_SHELL_BUSY without
 * emitting a byte or touching the filesystem. The caller, not this layer, is
 * responsible for keeping those callbacks from reordering or editing the
 * borrowed YanFs, YanSearch, YanSearchTerms and the line buffer. */

/* A line longer than this is refused as LINE_TOO_LONG before any parse. The
 * limit counts every byte of the line, and the line is not NUL-terminated:
 * zero bytes are refused as invalid input, not treated as a terminator. */
#define YAN_SHELL_LINE_MAX UINT32_C(1023)

/* Size of YanShell.scratch. cat reads the file in chunks of this many bytes,
 * which keeps the whole-block filesystem block off the task stack. */
#define YAN_SHELL_SCRATCH_SIZE 256u

typedef enum {
    /* The session continues. A command may still have produced a normal
     * ERROR line, for example UNKNOWN_COMMAND, USAGE *, NOT_FOUND or BUSY. */
    YAN_SHELL_OK = 0,
    /* A healthy `exit`. Nothing else returns this value. */
    YAN_SHELL_EXIT = 1,
    /* The filesystem or the search backend reported a state that forbids
     * continuing, or the output channel failed. Only the last attempted output
     * is guaranteed to have happened; a write command may already have changed
     * the filesystem. */
    YAN_SHELL_FATAL = 2,
    /* The call itself was invalid: a null or uninitialized shell, or a line
     * buffer that this API can prove is not addressable. No output, no I/O. */
    YAN_SHELL_INVALID = 3,
    /* A reentrant call while another call owns the instance. No output, no
     * I/O, and the outer call is unaffected. */
    YAN_SHELL_BUSY = 4
} YanShellResult;

/* Caller-owned byte sink. context may be NULL; putc returning false stops the
 * current command immediately and makes yan_shell_execute return
 * YAN_SHELL_FATAL. The callback must not modify the borrowed YanFs, YanSearch
 * or the line buffer, because the shell may still be reading them. */
typedef struct {
    void *context;
    bool (*putc)(void *context, uint8_t byte);
} YanShellOutput;

/* Memory context only. The fields are private to os/shell.c; callers
 * zero-initialize before yan_shell_init and never edit them afterwards.
 *
 * 0027 adds an optional metadata binding and its long-lived scratch. The
 * scratch is inside the shell so no command ever builds a large object on the
 * stack: one parsed info, one borrowed tag selection and the 1023-byte keyword
 * window the tag-stripped query is assembled into. `metadata`, `relations`
 * and `blocks`
 * stay NULL after the original yan_shell_init, so an unbound shell keeps
 * exactly the 0022-0026 behaviour and never grows the new commands by accident.
 * 0028 adds the optional relation binding; its long-lived relation context
 * lives in the caller's os/note_relations.h object rather than in the shell.
 * The 0032 block context likewise lives in the caller's os/note_blocks.h object. */
typedef struct {
    YanFs *fs;
    YanSearch *search;
    YanSearchTerms *terms;
    YanNoteContext *metadata;
    YanRelationContext *relations;
    YanBlockContext *blocks;
    YanImageContext *images;
    YanShellOutput output;
    bool initialized;
    bool busy;
    YanNoteInfo metadata_info;
    YanNoteTagFilter metadata_filter;
    uint8_t keywords[YAN_SHELL_LINE_MAX + 1u];
    char names[2][YAN_FS_NAME_MAX + 1u];
    uint8_t scratch[YAN_SHELL_SCRATCH_SIZE];
} YanShell;

/* Validates shell, fs, search, terms, output.putc and the protected-span
 * boundaries of both borrowed facades, then records the borrowed objects. No
 * filesystem I/O, no search I/O and no output.
 *
 * Every alias decision is pure address arithmetic and runs before any bool
 * field of the Shell is read: the Shell, filesystem, literal Search and term
 * facade, and both backend contexts must be pairwise disjoint. Each backend's
 * borrowed source may be that same filesystem, and the two sources may overlap
 * each other read-only, but a source must not overlap a foreign context. A
 * nonempty protected span must have a non-NULL base whose range does not leave
 * uintptr_t. A shell placed inside any of them is rejected without a load that
 * could be undefined, and the rejected regions are left byte-identical.
 *
 * A null shell, fs, search or terms, an uninitialized facade, a malformed span,
 * an overlapping pair or a null putc returns YAN_SHELL_INVALID. Re-initializing
 * an instance that is currently inside yan_shell_execute returns YAN_SHELL_BUSY;
 * an idle instance may be re-initialized, which is how a caller swaps in a
 * different backend. */
YanShellResult yan_shell_init(YanShell *, YanFs *, YanSearch *,
                              YanSearchTerms *, YanShellOutput);

/* 0027 optional metadata binding. The shell borrows a caller-owned, long-lived
 * YanNoteContext and only uses it when a line actually needs it; an unbound
 * shell rejects the metadata commands with the original UNKNOWN_COMMAND and
 * never treats a tag token as an operator.
 *
 * `note` must belong to the same filesystem the shell already borrows, must be
 * a non-NULL, in-range span, and must not overlap the shell, the filesystem,
 * either facade or either protected backend span. The full shell extent is
 * validated before its initialized/busy fields; after that, the note span and
 * all protected aliases are checked before any note field is read. The call
 * performs no I/O and emits no byte.
 *
 * An active shell returns YAN_SHELL_BUSY; a NULL context unbinds and returns
 * YAN_SHELL_OK; a mismatched filesystem, an uninitialized context or a bad
 * span returns YAN_SHELL_INVALID. Unbinding never touches the filesystem or the
 * service context, so a caller can drop the binding and keep the old command
 * set. */
YanShellResult yan_shell_bind_metadata(YanShell *, YanNoteContext *note);

/* 0028 optional relation binding. The shell borrows a caller-owned, long-lived
 * YanRelationContext so the three relation commands can run without the shell
 * traversing the filesystem or ranking candidates; an unbound shell keeps the
 * original UNKNOWN_COMMAND for `links`, `backlinks` and `related`.
 *
 * `relations` must belong to the same filesystem the shell already borrows,
 * must be a non-NULL, in-range span, and must not overlap the shell, the
 * filesystem, either facade, either protected backend span, or a currently
 * bound metadata context. The full shell extent is checked before its
 * initialized/busy fields; after that, the relation span and every protected
 * alias are checked before any relation field is read. The call performs no I/O
 * and emits no byte.
 *
 * A valid context is published, and the shell routes `links`, `backlinks` and
 * `related` through the service after the binding succeeds. A NULL context
 * unbinds and returns YAN_SHELL_OK. An active shell returns YAN_SHELL_BUSY; a
 * mismatched filesystem, an uninitialized relation context and a bad span
 * return YAN_SHELL_INVALID, while a busy relation context returns
 * YAN_SHELL_BUSY. */
YanShellResult yan_shell_bind_relations(YanShell *, YanRelationContext *);

/* Optional 0032 binding. Same filesystem and protected-span lifetime rules as
 * the other bindings; NULL unbinds, BUSY precedes all bind parameters. The
 * unbound shell keeps its previous command set and help byte-for-byte. */
YanShellResult yan_shell_bind_blocks(YanShell *, YanBlockContext *);
YanShellResult yan_shell_bind_images(YanShell *, YanImageContext *);

/* Runs one net line, already stripped of CR/LF by the caller's line reader.
 *
 * line points at length bytes that are legal to read; length may be zero, in
 * which case line may be NULL. The API rejects a line that overlaps the whole
 * YanShell, the whole YanFs, the whole YanSearch or either protected span
 * declared by the Search's backend, and one whose [line, line + length) range
 * would leave the uintptr_t address space, with YAN_SHELL_INVALID before any
 * output or filesystem call. What the caller does beyond that addressability is
 * the caller's precondition.
 *
 * The line length and control-byte checks run first and touch no filesystem
 * state. Only then does a read-only look at the borrowed filesystem's state
 * fields decide that the session may continue: it must be initialized, mounted
 * and not faulted, and otherwise the call reports that state - with
 * YAN_SHELL_FATAL for a state that forbids continuing. A filesystem that was
 * never initialized (YanFs.initialized false) is reported as the ordinary
 * INVALID-class error, not as a new fatal state. An initialized but unmounted
 * filesystem reports fatal NOT_MOUNTED. The production terminal initializes it
 * before the first line, so the path is unreachable there. A healthy `exit` in
 * particular cannot be reported on an unmounted or faulted filesystem, and a
 * NULL zero-length line follows the same path as a non-NULL empty line so a
 * fatal filesystem cannot be continued by pressing Enter.
 *
 * The line is not modified. A zero byte or a DEL byte, like any other C0
 * control byte, rejects the whole line as INVALID_INPUT so the bytes on either
 * side are never spliced into a command.
 *
 * `grep` grammar: exactly one non-empty PATTERN. The bare form is one token
 * with no space or double quote and may not start with `-`; the quoted form is
 * one outer pair of double quotes whose interior bytes and spaces are literal
 * (no escapes or single-quote interpretation, no inner double quote).
 * `grep " "` is a valid
 * one-space query and `grep "-i"` is a literal query for `-i`. Any other form
 * prints ERROR USAGE and performs no Search or filesystem call.
 *
 * 0026 `search`: the whole query after the command, optionally wrapped in one
 * outer pair of double quotes; the quoted interior bytes are literal. A bare
 * query may not start with `-`, and an inner double quote, an empty query, an
 * extra token after a quoted query and a facade INVALID answer all print ERROR
 * USAGE with zero filesystem I/O. A successful query prints FILE:LINE: followed
 * by the escaped raw snippet (with `...` on a truncated side) and then
 * `OK search total= shown= skipped= mode=index|scan`. `rebuild` takes no
 * argument and prints `OK rebuild` or maps the source error; `index status`
 * prints one `INDEX state= source= terms= postings=` line then `OK index`, and
 * `index clear` prints `OK index`.
 *
 * `index status` and `index clear` are pure memory operations and are accepted
 * even when the borrowed filesystem is unmounted, faulted or uninitialized:
 * after the line length/control/range checks, an exact valid management line is
 * routed before the filesystem health guard. Every other command, including an
 * invalid `index` grammar and an empty or `exit` line, keeps the original health
 * priority.
 *
 * 0028: a bound relation context is borrowed for the whole call, so an aliasing
 * line is rejected with YAN_SHELL_INVALID before any parse. A bound shell
 * routes `links`, `backlinks` and `related` to the relation service and formats
 * one CRLF row per callback plus the summary receipt; an unbound shell keeps
 * the three names as UNKNOWN_COMMAND.
 *
 * 0027: a bound shell also protects the metadata context span from an aliasing
 * line, routes `meta show|set|tag|link|list` after the health guard, and takes
 * a bare `search` query whose independent tokens start with `tag:` into the
 * filtered entry point. Unbound, `meta` is the ordinary UNKNOWN_COMMAND and a
 * bare query keeps the old keyword grammar; the whole outer-quoted form is
 * always the old grammar, because the tag operator is never recognised inside
 * quotes. After removing tag tokens, the first keyword must not begin with
 * '-'; internal '-' and the whole outer-quoted form retain the old grammar. */
YanShellResult yan_shell_execute(YanShell *, const uint8_t *line, uint32_t length);

#endif
