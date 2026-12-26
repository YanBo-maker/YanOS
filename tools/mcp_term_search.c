#define _XOPEN_SOURCE 700
#include "mcp_term_search.h"
#include "search_terms_linear.h"
#include "semantic_posix.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <yyjson.h>

typedef struct { char *buf; size_t len, cap; bool bad; } Comp;
typedef struct { const YanSemanticSource *base; const volatile sig_atomic_t *cancel; } CancelSrc;
typedef struct { YanFsBlockIo base; const volatile sig_atomic_t *cancel; } CancelIo;
typedef struct {
    char name[32]; uint32_t line, snippet_len; uint16_t score;
    bool left_trunc, right_trunc; uint8_t snippet[YAN_SEARCH_TERMS_SNIPPET_MAX];
} TermRow;
typedef struct {
    YanSearchTerms *terms; const volatile sig_atomic_t *cancel;
    TermRow *rows; uint32_t count;
} Collect;

static void add(Comp *c, const char *s)
{
    size_t n = strlen(s);
    if (c->bad || n > c->cap - c->len) { c->bad = true; return; }
    memcpy(c->buf + c->len, s, n); c->len += n; c->buf[c->len] = '\0';
}
const char *yan_mcp_term_search_tool_json(void)
{
    static char buf[3072]; static bool ready;
    if (ready) return buf;
    Comp c = {buf, 0, sizeof buf - 1, false}; buf[0] = '\0';
    add(&c, "{\"name\":\"yanos_term_search\",\"description\":\"Read-only 0026/0027 term search with optional exact tag: AND filtering over YanFS without an embedding model or index. Accepts bare tag:TAG operators and/or structured tags (at most 16 distinct); tag-only queries fail with INVALID; active tags fail with METADATA if any valid text file has a broken @yan-note header.\",\"inputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"query\"],\"properties\":{\"query\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":1023},\"tags\":{\"type\":\"array\",\"items\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":63}},\"expected_source\":{\"type\":\"string\",\"pattern\":\"^[0-9a-f]{64}$\"}}},");
    add(&c, "\"outputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"schema_version\",\"operation\",\"source_sha256\",\"query\",\"tags\",\"total\",\"shown\",\"skipped\",\"results\"],\"properties\":{\"schema_version\":{\"const\":1},\"operation\":{\"const\":\"term_search\"},\"source_sha256\":{\"type\":\"string\",\"pattern\":\"^[0-9a-f]{64}$\"},\"query\":{\"type\":\"string\"},\"tags\":{\"type\":\"array\",\"maxItems\":16,\"items\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":63}},\"total\":{\"type\":\"integer\",\"minimum\":0},\"shown\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":20},\"skipped\":{\"type\":\"integer\",\"minimum\":0},\"results\":{\"type\":\"array\",\"maxItems\":20,\"items\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"file\",\"line\",\"score\",\"snippet\",\"left_truncated\",\"right_truncated\"],\"properties\":{\"file\":{\"type\":\"string\"},\"line\":{\"type\":\"integer\",\"minimum\":1},\"score\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":4080},\"snippet\":{\"type\":\"string\"},\"left_truncated\":{\"type\":\"boolean\"},\"right_truncated\":{\"type\":\"boolean\"}}}}}},");
    add(&c, "\"annotations\":{\"readOnlyHint\":true,\"destructiveHint\":false,\"idempotentHint\":true,\"openWorldHint\":false}}");
    return c.bad ? NULL : ((ready = true), buf);
}
const char *yan_mcp_term_search_result_name(YanMcpTermSearchResult r)
{
    static const char *const n[] = {"OK","INVALID","BUSY","STALE","NOT_FOUND",
        "METADATA","CORRUPT","UNSUPPORTED","LIMIT","IO"};
    return (unsigned)r < sizeof n / sizeof n[0] ? n[r] : "IO";
}
static bool add_tag(YanNoteTagFilter *f, const uint8_t *s, uint32_t len)
{
    if (!s || !len || len > YAN_NOTE_TAG_MAX || !yan_note_tag_valid(s, len)) return false;
    for (uint16_t i = 0u; i < f->count; ++i)
        if (f->length[i] == (uint16_t)len && !memcmp(f->tag[i], s, len)) return true;
    if (f->count >= YAN_NOTE_TAG_MAX_COUNT) return false;
    f->length[f->count] = (uint16_t)len;
    memcpy(f->tag[f->count++], s, len);
    return true;
}
bool yan_mcp_term_search_parse(const uint8_t *query, uint32_t query_len,
    const uint8_t (*tags)[64], const uint16_t *tag_lens, uint32_t tag_count,
    YanNoteTagFilter *out_filter, uint8_t out_keywords[1024], uint32_t *out_keyword_len)
{
    if (!query || !out_filter || !out_keywords || !out_keyword_len || !query_len ||
        query_len > YAN_SEARCH_TERMS_QUERY_MAX || memchr(query, 0, query_len) ||
        (tag_count && (!tags || !tag_lens))) return false;
    memset(out_filter, 0, sizeof *out_filter); *out_keyword_len = 0u;
    for (uint32_t i = 0u; i < tag_count; ++i)
        if (!add_tag(out_filter, tags[i], tag_lens[i])) return false;
    uint32_t at = 0u, written = 0u;
    while (at < query_len && query[at] == (uint8_t)' ') ++at;
    if (at == query_len) return false;
    if (query[at] == (uint8_t)'"') {
        uint32_t start = at + 1u, end = start;
        while (end < query_len && query[end] != (uint8_t)'"') ++end;
        if (end == query_len || end == start) return false;
        for (uint32_t i = end + 1u; i < query_len; ++i)
            if (query[i] != (uint8_t)' ') return false;
        written = end - start;
        memcpy(out_keywords, query + start, written);
    } else {
        bool have_kw = false;
        for (;;) {
            while (at < query_len && query[at] == (uint8_t)' ') ++at;
            if (at == query_len) break;
            uint32_t start = at;
            while (at < query_len && query[at] != (uint8_t)' ') ++at;
            uint32_t len = at - start;
            if (len >= 4u && !memcmp(query + start, "tag:", 4u)) {
                if (!add_tag(out_filter, query + start + 4u, len - 4u)) return false;
                continue;
            }
            if ((!have_kw && query[start] == (uint8_t)'-') || memchr(query + start, '"', len)) return false;
            if (have_kw) {
                if (written >= YAN_SEARCH_TERMS_QUERY_MAX) return false;
                out_keywords[written++] = (uint8_t)' ';
            }
            if (len > YAN_SEARCH_TERMS_QUERY_MAX - written) return false;
            memcpy(out_keywords + written, query + start, len);
            written += len; have_kw = true;
        }
        if (!have_kw || !written) return false;
    }
    out_keywords[written] = '\0';
    YanSearchTermsQuery parsed;
    if (yan_search_terms_parse(out_keywords, written, &parsed) != YAN_SEARCH_TERMS_OK) return false;
    *out_keyword_len = written;
    return true;
}
static bool cancelled(const volatile sig_atomic_t *c) { return c != NULL && *c != 0; }
static YanMcpTermSearchResult map_open(YanImageOpenResult r)
{
    switch (r) {
    case YAN_IMAGE_OPEN_OK: return YAN_MCP_TERM_SEARCH_OK;
    case YAN_IMAGE_OPEN_INVALID: return YAN_MCP_TERM_SEARCH_INVALID;
    case YAN_IMAGE_OPEN_BUSY: return YAN_MCP_TERM_SEARCH_BUSY;
    case YAN_IMAGE_OPEN_CORRUPT: return YAN_MCP_TERM_SEARCH_CORRUPT;
    case YAN_IMAGE_OPEN_UNSUPPORTED: return YAN_MCP_TERM_SEARCH_UNSUPPORTED;
    default: return YAN_MCP_TERM_SEARCH_IO;
    }
}
static YanMcpTermSearchResult map_terms(YanSearchTermsResult r)
{
    switch (r) {
    case YAN_SEARCH_TERMS_OK: return YAN_MCP_TERM_SEARCH_OK;
    case YAN_SEARCH_TERMS_METADATA: return YAN_MCP_TERM_SEARCH_METADATA;
    case YAN_SEARCH_TERMS_CORRUPT: return YAN_MCP_TERM_SEARCH_CORRUPT;
    case YAN_SEARCH_TERMS_UNSUPPORTED: return YAN_MCP_TERM_SEARCH_UNSUPPORTED;
    case YAN_SEARCH_TERMS_BUSY: return YAN_MCP_TERM_SEARCH_BUSY;
    case YAN_SEARCH_TERMS_INVALID: return YAN_MCP_TERM_SEARCH_INVALID;
    default: return YAN_MCP_TERM_SEARCH_IO;
    }
}
static YanSemanticResult c_next(void *ctx, uint32_t *cur, YanSemanticFile *out)
{ const CancelSrc *s = ctx; return cancelled(s->cancel) ? YAN_SEMANTIC_CANCELLED : s->base->next(s->base->context, cur, out); }
static YanSemanticResult c_read(void *ctx, const char *n, uint32_t off, uint8_t *buf, uint32_t len)
{ const CancelSrc *s = ctx; return cancelled(s->cancel) ? YAN_SEMANTIC_CANCELLED : s->base->read(s->base->context, n, off, buf, len); }
static YanFsIoResult io_cap(void *ctx, uint64_t *blocks)
{ const CancelIo *io = ctx; return cancelled(io->cancel) ? YAN_FS_IO_ERROR : io->base.capacity(io->base.context, blocks); }
static YanFsIoResult io_read(void *ctx, uint32_t lba, uint8_t *out)
{
    const CancelIo *io = ctx;
    if (cancelled(io->cancel)) return YAN_FS_IO_ERROR;
    YanFsIoResult r = io->base.read_block(io->base.context, lba, out);
    return (r == YAN_FS_IO_OK && cancelled(io->cancel)) ? YAN_FS_IO_ERROR : r;
}
static YanFsIoResult io_write(void *ctx, uint32_t lba, const uint8_t *in)
{ (void)ctx; (void)lba; (void)in; return YAN_FS_IO_ERROR; }
static YanMcpTermSearchResult open_resolved(const char *resolved, YanSemanticPosix *a)
{
    memset(a, 0, sizeof *a); a->image_fd = a->index_fd = -1;
    int vfd = open(resolved, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (vfd < 0) return (errno == ENOENT || errno == ENOTDIR) ? YAN_MCP_TERM_SEARCH_NOT_FOUND : YAN_MCP_TERM_SEARCH_IO;
    struct stat vs, as;
    if (fstat(vfd, &vs) != 0 || !S_ISREG(vs.st_mode)) { (void)close(vfd); return YAN_MCP_TERM_SEARCH_IO; }
    YanImageOpenResult r = yan_semantic_posix_open_image_ex(a, resolved);
    bool ok = r == YAN_IMAGE_OPEN_OK && fstat(a->image_fd, &as) == 0 && as.st_dev == vs.st_dev && as.st_ino == vs.st_ino;
    (void)close(vfd);
    if (r != YAN_IMAGE_OPEN_OK || !ok) { (void)yan_semantic_posix_cleanup(a); return r != YAN_IMAGE_OPEN_OK ? map_open(r) : YAN_MCP_TERM_SEARCH_IO; }
    return YAN_MCP_TERM_SEARCH_OK;
}
static YanMcpTermSearchResult digest_adapter(YanSemanticPosix *a, const volatile sig_atomic_t *c, uint8_t out[32])
{
    if (cancelled(c)) return YAN_MCP_TERM_SEARCH_IO;
    YanSemanticSource base; yan_semantic_posix_bind_source(a, &base);
    CancelSrc cs = {&base, c}; YanSemanticSource src = {&cs, sizeof cs, c_next, c_read, base.file_capacity};
    return yan_semantic_source_digest(&src, out) == YAN_SEMANTIC_OK ? YAN_MCP_TERM_SEARCH_OK : YAN_MCP_TERM_SEARCH_IO;
}
static bool on_match(void *ctx, const YanSearchTermsMatch *m)
{
    Collect *col = ctx;
    if (cancelled(col->cancel) || col->count >= YAN_SEARCH_TERMS_SHOWN_MAX || !m->name ||
        m->snippet_length > YAN_SEARCH_TERMS_SNIPPET_MAX) return false;
    TermRow *row = &col->rows[col->count];
    size_t nlen = strnlen(m->name, 31u);
    memcpy(row->name, m->name, nlen); row->name[nlen] = '\0';
    row->line = m->line_number; row->score = m->score; row->snippet_len = m->snippet_length;
    row->left_trunc = m->left_truncated; row->right_trunc = m->right_truncated;
    for (uint32_t off = 0u; off < m->snippet_length;) {
        const uint8_t *bytes = NULL; uint32_t got = 0u;
        if (yan_search_terms_read_snippet(col->terms, off, m->snippet_length - off, &bytes, &got) != YAN_SEARCH_TERMS_OK ||
            !got || got > m->snippet_length - off || !bytes) return false;
        memcpy(row->snippet + off, bytes, got); off += got;
    }
    col->count += 1u; return true;
}
static YanMcpTermSearchResult encode(const uint8_t sha[32], const uint8_t *query, uint32_t query_len,
    const YanNoteTagFilter *f, const YanSearchTermsSummary *sum, const Collect *col, char **payload, size_t *length)
{
    static const char hex[] = "0123456789abcdef"; char s[65];
    for (unsigned i = 0; i < 32u; ++i) { s[2u * i] = hex[sha[i] >> 4]; s[2u * i + 1u] = hex[sha[i] & 15u]; }
    s[64] = '\0';
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    yyjson_mut_val *root = doc ? yyjson_mut_obj(doc) : NULL, *tarr = root ? yyjson_mut_arr(doc) : NULL, *rarr = root ? yyjson_mut_arr(doc) : NULL;
    if (doc) yyjson_mut_doc_set_root(doc, root);
    bool ok = root && tarr && rarr && yyjson_mut_obj_add_uint(doc, root, "schema_version", 1) &&
        yyjson_mut_obj_add_str(doc, root, "operation", "term_search") && yyjson_mut_obj_add_strcpy(doc, root, "source_sha256", s) &&
        yyjson_mut_obj_add_strncpy(doc, root, "query", (const char *)query, query_len);
    for (uint16_t i = 0; ok && i < f->count; ++i)
        ok = yyjson_mut_arr_add_strncpy(doc, tarr, (const char *)f->tag[i], f->length[i]);
    ok = ok && yyjson_mut_obj_add_val(doc, root, "tags", tarr) && yyjson_mut_obj_add_uint(doc, root, "total", sum->total) &&
        yyjson_mut_obj_add_uint(doc, root, "shown", sum->shown) && yyjson_mut_obj_add_uint(doc, root, "skipped", sum->skipped);
    for (uint32_t i = 0; ok && i < col->count; ++i) {
        const TermRow *row = &col->rows[i]; yyjson_mut_val *it = yyjson_mut_obj(doc);
        ok = it && yyjson_mut_obj_add_strcpy(doc, it, "file", row->name) && yyjson_mut_obj_add_uint(doc, it, "line", row->line) &&
            yyjson_mut_obj_add_uint(doc, it, "score", row->score) && yyjson_mut_obj_add_strncpy(doc, it, "snippet", (const char *)row->snippet, row->snippet_len) &&
            yyjson_mut_obj_add_bool(doc, it, "left_truncated", row->left_trunc) && yyjson_mut_obj_add_bool(doc, it, "right_truncated", row->right_trunc) &&
            yyjson_mut_arr_add_val(rarr, it);
    }
    if (ok && yyjson_mut_obj_add_val(doc, root, "results", rarr)) *payload = yyjson_mut_write_opts(doc, 0, NULL, length, NULL);
    yyjson_mut_doc_free(doc);
    if (!*payload) return YAN_MCP_TERM_SEARCH_IO;
    if (*length > YAN_MCP_TERM_SEARCH_OUTPUT_MAX) { free(*payload); *payload = NULL; *length = 0u; return YAN_MCP_TERM_SEARCH_LIMIT; }
    return YAN_MCP_TERM_SEARCH_OK;
}
YanMcpTermSearchResult yan_mcp_term_search_execute(const char *image,
    const uint8_t *query, uint32_t query_len, const uint8_t (*tags)[64],
    const uint16_t *tag_lens, uint32_t tag_count, const uint8_t *expected_source,
    const volatile sig_atomic_t *cancel, char **payload, size_t *length)
{
    if (!payload || !length) return YAN_MCP_TERM_SEARCH_INVALID;
    *payload = NULL; *length = 0u;
    YanNoteTagFilter filter; uint8_t keywords[1024]; uint32_t kw_len = 0u;
    if (!image || !*image || !yan_mcp_term_search_parse(query, query_len, tags, tag_lens, tag_count, &filter, keywords, &kw_len))
        return YAN_MCP_TERM_SEARCH_INVALID;
    if (cancelled(cancel)) return YAN_MCP_TERM_SEARCH_IO;
    char *resolved = realpath(image, NULL);
    if (!resolved) return (errno == ENOENT || errno == ENOTDIR) ? YAN_MCP_TERM_SEARCH_NOT_FOUND : YAN_MCP_TERM_SEARCH_IO;
    YanSemanticPosix a; uint8_t before[32], after[32];
    YanMcpTermSearchResult res = open_resolved(resolved, &a);
    if (res != YAN_MCP_TERM_SEARCH_OK) { free(resolved); return res; }
    res = digest_adapter(&a, cancel, before);
    if (res == YAN_MCP_TERM_SEARCH_OK && expected_source && memcmp(expected_source, before, 32u)) res = YAN_MCP_TERM_SEARCH_STALE;
    YanSearchTermsLinear *linear = NULL; YanSearchTerms *terms = NULL; uint8_t *eligible = NULL; TermRow *rows = NULL;
    YanSearchTermsSummary sum = {0}; Collect col = {0};
    if (res == YAN_MCP_TERM_SEARCH_OK) {
        uint32_t ebytes = yan_search_terms_linear_storage_bytes(a.fs.entry_capacity);
        linear = calloc(1, sizeof *linear); terms = calloc(1, sizeof *terms);
        eligible = calloc(ebytes ? ebytes : 1u, 1); rows = calloc(YAN_SEARCH_TERMS_SHOWN_MAX, sizeof *rows);
        if (!linear || !terms || !eligible || !rows) res = YAN_MCP_TERM_SEARCH_IO;
    }
    if (res == YAN_MCP_TERM_SEARCH_OK) {
        YanFsBlockIo saved_io = a.fs.io; CancelIo cio = {saved_io, cancel};
        a.fs.io = (YanFsBlockIo){&cio, io_cap, io_read, io_write};
        YanSearchTermsResult tr = yan_search_terms_linear_init(linear, &a.fs, eligible);
        if (tr == YAN_SEARCH_TERMS_OK) tr = yan_search_terms_init(terms, yan_search_terms_linear_backend(linear));
        col = (Collect){terms, cancel, rows, 0u}; YanSearchTermsSink sink = {&col, on_match, NULL};
        if (tr == YAN_SEARCH_TERMS_OK)
            tr = filter.count ? yan_search_terms_filtered(terms, keywords, kw_len, &filter, sink, &sum)
                              : yan_search_terms(terms, keywords, kw_len, sink, &sum);
        a.fs.io = saved_io;
        res = cancelled(cancel) ? YAN_MCP_TERM_SEARCH_IO : map_terms(tr);
        if (res == YAN_MCP_TERM_SEARCH_OK && col.count != sum.shown) res = YAN_MCP_TERM_SEARCH_IO;
    }
    free(eligible); free(terms); free(linear);
    YanSemanticResult closed = yan_semantic_posix_cleanup(&a);
    if (res == YAN_MCP_TERM_SEARCH_OK && closed != YAN_SEMANTIC_OK) res = YAN_MCP_TERM_SEARCH_IO;
    if (res == YAN_MCP_TERM_SEARCH_OK && (res = open_resolved(resolved, &a)) == YAN_MCP_TERM_SEARCH_OK) {
        res = digest_adapter(&a, cancel, after);
        closed = yan_semantic_posix_cleanup(&a);
        if (res == YAN_MCP_TERM_SEARCH_OK && closed != YAN_SEMANTIC_OK) res = YAN_MCP_TERM_SEARCH_IO;
        if (res == YAN_MCP_TERM_SEARCH_OK && memcmp(before, after, 32u)) res = YAN_MCP_TERM_SEARCH_STALE;
    }
    if (res == YAN_MCP_TERM_SEARCH_OK) res = encode(after, query, query_len, &filter, &sum, &col, payload, length);
    free(rows); free(resolved);
    if (res != YAN_MCP_TERM_SEARCH_OK) { free(*payload); *payload = NULL; *length = 0u; }
    return res;
}
