#define _XOPEN_SOURCE 700
#include "image_assets.h"
#include "note_write.h"
#include "semantic_posix.h"
#include "semantic_sha256.h"
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#define IMG_INDEX_MAX_BYTES (YAN_IMAGE_INDEX_MAX * 105u)
typedef struct { YanImageEntry *items; uint32_t count; } IndexVec;
typedef struct { const YanSemanticSource *base; const volatile sig_atomic_t *cancel; } CancelSrc;
typedef struct {
    char *assets_path; int assets_fd, img_fd;
    bool created_assets, created_img, has_assets_id, has_img_id;
    dev_t assets_dev, img_dev; ino_t assets_ino, img_ino;
} SidecarDirs;
static bool cancelled(const volatile sig_atomic_t *c) { return c != NULL && *c != 0; }
static YanImageAssetResult map_errno(int e) { return (e == ENOSPC || e == EDQUOT) ? YAN_IMAGE_ASSET_NOSPACE : YAN_IMAGE_ASSET_IO; }
static YanImageAssetResult map_fs(YanFsResult r) {
    switch (r) { case YAN_FS_OK: return YAN_IMAGE_ASSET_OK; case YAN_FS_INVALID: return YAN_IMAGE_ASSET_INVALID; case YAN_FS_BUSY: return YAN_IMAGE_ASSET_BUSY;
    case YAN_FS_EXISTS: return YAN_IMAGE_ASSET_EXISTS; case YAN_FS_NOT_FOUND: return YAN_IMAGE_ASSET_NOT_FOUND; case YAN_FS_DIRECTORY_FULL: return YAN_IMAGE_ASSET_DIRECTORY_FULL;
    case YAN_FS_NOSPACE: return YAN_IMAGE_ASSET_NOSPACE; case YAN_FS_CORRUPT: return YAN_IMAGE_ASSET_CORRUPT; case YAN_FS_UNSUPPORTED: return YAN_IMAGE_ASSET_UNSUPPORTED; default: return YAN_IMAGE_ASSET_IO; }
}
static YanImageAssetResult map_open(YanImageOpenResult r) {
    switch (r) { case YAN_IMAGE_OPEN_OK: return YAN_IMAGE_ASSET_OK; case YAN_IMAGE_OPEN_INVALID: return YAN_IMAGE_ASSET_INVALID; case YAN_IMAGE_OPEN_BUSY: return YAN_IMAGE_ASSET_BUSY;
    case YAN_IMAGE_OPEN_CORRUPT: return YAN_IMAGE_ASSET_CORRUPT; case YAN_IMAGE_OPEN_UNSUPPORTED: return YAN_IMAGE_ASSET_UNSUPPORTED; default: return YAN_IMAGE_ASSET_IO; }
}
static YanImageAssetResult map_semantic(YanSemanticResult r) {
    switch (r) { case YAN_SEMANTIC_OK: return YAN_IMAGE_ASSET_OK; case YAN_SEMANTIC_INVALID: return YAN_IMAGE_ASSET_INVALID; case YAN_SEMANTIC_BUSY: return YAN_IMAGE_ASSET_BUSY;
    case YAN_SEMANTIC_STALE: return YAN_IMAGE_ASSET_STALE; case YAN_SEMANTIC_NOSPACE: return YAN_IMAGE_ASSET_NOSPACE; case YAN_SEMANTIC_CORRUPT: return YAN_IMAGE_ASSET_CORRUPT;
    case YAN_SEMANTIC_UNSUPPORTED: return YAN_IMAGE_ASSET_UNSUPPORTED; case YAN_SEMANTIC_MISSING: case YAN_SEMANTIC_NOT_FOUND: return YAN_IMAGE_ASSET_NOT_FOUND; default: return YAN_IMAGE_ASSET_IO; }
}
const char *yan_image_asset_result_name(YanImageAssetResult r) {
    static const char *const n[] = {"OK","INVALID","INVALID_IMAGE","TOO_LARGE","BUSY","STALE","EXISTS","NOT_FOUND","IMAGE_INDEX","IMAGE_LIMIT","DIRECTORY_FULL","NOSPACE","ASSET_MISSING","ASSET_CORRUPT","DEPENDENCY","CORRUPT","UNSUPPORTED","IO"};
    return (unsigned)r < sizeof n / sizeof n[0] ? n[r] : "INVALID";
}
void yan_image_assets_read_free(YanImageAssetRead *out) { if (out != NULL) { free(out->data); memset(out, 0, sizeof *out); } }
void yan_image_assets_import_free(YanImageImportResult *out) { if (out != NULL) { free(out->old_index); free(out->new_index); memset(out, 0, sizeof *out); } }
static bool sha256_hex(const uint8_t *bytes, size_t len, char out[65]) {
    static const char hex[] = "0123456789abcdef"; YanSemanticSha256 h = {0}; uint8_t d[32];
    if (yan_semantic_sha256_init(&h) != YAN_SEMANTIC_OK || yan_semantic_sha256_update(&h, bytes, len) != YAN_SEMANTIC_OK || yan_semantic_sha256_final(&h, d) != YAN_SEMANTIC_OK) return false;
    for (unsigned i = 0; i < 32u; ++i) { out[2u * i] = hex[d[i] >> 4]; out[2u * i + 1u] = hex[d[i] & 15u]; } out[64] = '\0'; return true;
}
static YanSemanticResult c_next(void *ctx, uint32_t *cur, YanSemanticFile *out) { const CancelSrc *s = ctx; return cancelled(s->cancel) ? YAN_SEMANTIC_CANCELLED : s->base->next(s->base->context, cur, out); }
static YanSemanticResult c_read(void *ctx, const char *n, uint32_t off, uint8_t *buf, uint32_t len) { const CancelSrc *s = ctx; return cancelled(s->cancel) ? YAN_SEMANTIC_CANCELLED : s->base->read(s->base->context, n, off, buf, len); }
static YanImageAssetResult digest_adapter(YanSemanticPosix *a, const volatile sig_atomic_t *c, uint8_t out[32]) {
    if (cancelled(c)) return YAN_IMAGE_ASSET_IO;
    YanSemanticSource base; yan_semantic_posix_bind_source(a, &base); CancelSrc cs = {&base, c}; YanSemanticSource src = {&cs, sizeof cs, c_next, c_read, base.file_capacity};
    return map_semantic(yan_semantic_source_digest(&src, out));
}
static YanImageAssetResult resolve_image(const char *image, char **resolved) { *resolved = realpath(image, NULL); return *resolved != NULL ? YAN_IMAGE_ASSET_OK : ((errno == ENOENT || errno == ENOTDIR) ? YAN_IMAGE_ASSET_NOT_FOUND : YAN_IMAGE_ASSET_IO); }
static YanImageAssetResult open_resolved(const char *resolved, YanSemanticPosix *a) {
    memset(a, 0, sizeof *a); a->image_fd = a->index_fd = -1; int vfd = open(resolved, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (vfd < 0) return (errno == ENOENT || errno == ENOTDIR) ? YAN_IMAGE_ASSET_NOT_FOUND : YAN_IMAGE_ASSET_IO;
    struct stat vs, as; if (fstat(vfd, &vs) != 0 || !S_ISREG(vs.st_mode)) { (void)close(vfd); return YAN_IMAGE_ASSET_IO; }
    YanImageOpenResult r = yan_semantic_posix_open_image_ex(a, resolved);
    bool ok = r == YAN_IMAGE_OPEN_OK && fstat(a->image_fd, &as) == 0 && as.st_dev == vs.st_dev && as.st_ino == vs.st_ino; (void)close(vfd);
    if (r != YAN_IMAGE_OPEN_OK || !ok) { (void)yan_semantic_posix_cleanup(a); return r != YAN_IMAGE_OPEN_OK ? map_open(r) : YAN_IMAGE_ASSET_IO; } return YAN_IMAGE_ASSET_OK;
}
static YanImageAssetResult digest_resolved(const char *resolved, const volatile sig_atomic_t *c, uint8_t out[32]) {
    YanSemanticPosix a; YanImageAssetResult r = open_resolved(resolved, &a); if (r == YAN_IMAGE_ASSET_OK) r = digest_adapter(&a, c, out);
    YanSemanticResult cl = yan_semantic_posix_cleanup(&a); return (r == YAN_IMAGE_ASSET_OK && cl != YAN_SEMANTIC_OK) ? map_semantic(cl) : r;
}
static bool index_sink(void *ctx, const YanImageEntry *e) { IndexVec *v = ctx; if (v->count >= YAN_IMAGE_INDEX_MAX) return false; v->items[v->count++] = *e; return true; }
static YanImageAssetResult load_index(YanFs *fs, const volatile sig_atomic_t *c, YanImageEntry *items, uint32_t *count, bool *exists, uint8_t **raw_out, uint32_t *raw_len) {
    *count = 0; *exists = false; if (raw_out != NULL) { *raw_out = NULL; *raw_len = 0; }
    if (cancelled(c)) return YAN_IMAGE_ASSET_IO;
    YanFsInfo info; YanFsResult fr = yan_fs_stat(fs, YAN_IMAGE_INDEX_NAME, &info);
    if (fr == YAN_FS_NOT_FOUND || (fr == YAN_FS_OK && info.size_bytes == 0u)) {
        *exists = (fr == YAN_FS_OK); return (raw_out != NULL && (*raw_out = calloc(1, 1)) == NULL) ? YAN_IMAGE_ASSET_NOSPACE : YAN_IMAGE_ASSET_OK;
    }
    if (fr != YAN_FS_OK) return map_fs(fr);
    *exists = true; uint8_t *raw = NULL, buf[4096]; uint32_t off = 0u; IndexVec vec = {items, 0}; YanImageIndexParser p;
    if (raw_out != NULL && info.size_bytes <= IMG_INDEX_MAX_BYTES) {
        if ((raw = malloc((size_t)info.size_bytes + 1u)) == NULL) return YAN_IMAGE_ASSET_NOSPACE;
        raw[info.size_bytes] = '\0';
    }
    if (yan_image_index_init(&p, index_sink, &vec) != YAN_IMAGE_OK) { free(raw); return YAN_IMAGE_ASSET_IO; }
    while (off < info.size_bytes) {
        if (cancelled(c)) { free(raw); return YAN_IMAGE_ASSET_IO; }
        uint32_t chunk = info.size_bytes - off > sizeof buf ? (uint32_t)sizeof buf : info.size_bytes - off, got = 0u;
        fr = yan_fs_read(fs, YAN_IMAGE_INDEX_NAME, off, buf, chunk, &got);
        if (fr != YAN_FS_OK || got != chunk) { free(raw); return fr == YAN_FS_OK ? YAN_IMAGE_ASSET_IO : map_fs(fr); }
        if (raw != NULL) memcpy(raw + off, buf, got);
        YanImageResult ir = yan_image_index_feed(&p, buf, got);
        if (ir != YAN_IMAGE_OK) { free(raw); return (ir == YAN_IMAGE_LIMIT || ir == YAN_IMAGE_STOPPED) ? YAN_IMAGE_ASSET_IMAGE_LIMIT : YAN_IMAGE_ASSET_IMAGE_INDEX; }
        off += got;
    }
    YanImageResult ir = yan_image_index_finish(&p);
    if (ir != YAN_IMAGE_OK) { free(raw); return ir == YAN_IMAGE_LIMIT ? YAN_IMAGE_ASSET_IMAGE_LIMIT : YAN_IMAGE_ASSET_IMAGE_INDEX; }
    if (raw_out != NULL && raw == NULL) return YAN_IMAGE_ASSET_IMAGE_INDEX;
    *count = vec.count; if (raw_out != NULL) { *raw_out = raw; *raw_len = info.size_bytes; } return YAN_IMAGE_ASSET_OK;
}
static int find_entry(const YanImageEntry *items, uint32_t count, const char *name) { for (uint32_t i = 0; i < count; ++i) if (strcmp(items[i].name, name) == 0) return (int)i; return -1; }
static void close_sidecar(SidecarDirs *d) { if (d->img_fd >= 0) { (void)close(d->img_fd); d->img_fd = -1; } if (d->assets_fd >= 0) { (void)close(d->assets_fd); d->assets_fd = -1; } free(d->assets_path); d->assets_path = NULL; }
static bool rollback_sidecar(SidecarDirs *d, const char *name, bool has_file, dev_t fdev, ino_t fino) {
    bool ok = true; struct stat st;
    if (has_file && (d->img_fd < 0 || fstatat(d->img_fd, name, &st, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISREG(st.st_mode) || st.st_dev != fdev || st.st_ino != fino || unlinkat(d->img_fd, name, 0) != 0)) ok = false;
    if (d->img_fd >= 0) { (void)close(d->img_fd); d->img_fd = -1; }
    if (d->created_img && (!d->has_img_id || d->assets_fd < 0 || fstatat(d->assets_fd, "img", &st, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISDIR(st.st_mode) || st.st_dev != d->img_dev || st.st_ino != d->img_ino || unlinkat(d->assets_fd, "img", AT_REMOVEDIR) != 0)) ok = false;
    if (d->assets_fd >= 0) { (void)close(d->assets_fd); d->assets_fd = -1; }
    if (d->created_assets && (!d->has_assets_id || d->assets_path == NULL || lstat(d->assets_path, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_dev != d->assets_dev || st.st_ino != d->assets_ino || rmdir(d->assets_path) != 0)) ok = false;
    free(d->assets_path); d->assets_path = NULL; return ok;
}
static YanImageAssetResult open_dir_at(int pfd, const char *name, bool create, bool *made, bool *hid, dev_t *dev, ino_t *ino, int *out) {
    int flags = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC, fd = pfd < 0 ? open(name, flags) : openat(pfd, name, flags);
    if (fd < 0 && errno == ENOENT && create) { if ((pfd < 0 ? mkdir(name, 0700) : mkdirat(pfd, name, 0700)) != 0) return map_errno(errno); *made = true; fd = pfd < 0 ? open(name, flags) : openat(pfd, name, flags); }
    if (fd < 0) return (!create && errno == ENOENT) ? YAN_IMAGE_ASSET_ASSET_MISSING : map_errno(errno);
    struct stat st; if (fstat(fd, &st) != 0) { (void)close(fd); return YAN_IMAGE_ASSET_IO; }
    *dev = st.st_dev; *ino = st.st_ino; *hid = true; *out = fd; return YAN_IMAGE_ASSET_OK;
}
static YanImageAssetResult open_sidecar(const char *resolved, bool create, SidecarDirs *d) {
    memset(d, 0, sizeof *d); d->assets_fd = d->img_fd = -1; size_t len = strlen(resolved);
    if (len > SIZE_MAX - sizeof ".assets" || (d->assets_path = malloc(len + sizeof ".assets")) == NULL) return len > SIZE_MAX - sizeof ".assets" ? YAN_IMAGE_ASSET_IO : YAN_IMAGE_ASSET_NOSPACE;
    memcpy(d->assets_path, resolved, len); memcpy(d->assets_path + len, ".assets", sizeof ".assets");
    YanImageAssetResult r = open_dir_at(-1, d->assets_path, create, &d->created_assets, &d->has_assets_id, &d->assets_dev, &d->assets_ino, &d->assets_fd);
    if (r == YAN_IMAGE_ASSET_OK) r = open_dir_at(d->assets_fd, "img", create, &d->created_img, &d->has_img_id, &d->img_dev, &d->img_ino, &d->img_fd);
    if (r != YAN_IMAGE_ASSET_OK) (void)rollback_sidecar(d, NULL, false, 0, 0);
    return r;
}
static YanImageAssetResult read_exact_eof(int fd, uint32_t expected, bool drift_corrupt, const volatile sig_atomic_t *c, uint8_t **out) {
    uint8_t *buf = malloc(expected), extra; ssize_t probe; if (buf == NULL) return YAN_IMAGE_ASSET_NOSPACE;
    for (uint32_t off = 0u; off < expected; ) {
        if (cancelled(c)) { free(buf); return YAN_IMAGE_ASSET_IO; }
        ssize_t got = read(fd, buf + off, expected - off); if (got < 0 && errno == EINTR) continue;
        if (got <= 0) { free(buf); return (got == 0 && drift_corrupt) ? YAN_IMAGE_ASSET_ASSET_CORRUPT : YAN_IMAGE_ASSET_IO; } off += (uint32_t)got;
    }
    do { probe = read(fd, &extra, 1u); } while (probe < 0 && errno == EINTR);
    if (probe != 0) { free(buf); return (probe > 0 && drift_corrupt) ? YAN_IMAGE_ASSET_ASSET_CORRUPT : YAN_IMAGE_ASSET_IO; } *out = buf; return YAN_IMAGE_ASSET_OK;
}
static YanImageAssetResult verify_sidecar(const char *resolved, const YanImageEntry *e, const volatile sig_atomic_t *c, uint8_t **out_data) {
    SidecarDirs d; YanImageAssetResult r = open_sidecar(resolved, false, &d); if (r != YAN_IMAGE_ASSET_OK) return r;
    int fd = openat(d.img_fd, e->name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK), oe = fd < 0 ? errno : 0; close_sidecar(&d);
    if (fd < 0) return oe == ENOENT ? YAN_IMAGE_ASSET_ASSET_MISSING : YAN_IMAGE_ASSET_IO;
    struct stat st; uint8_t *buf = NULL; char hex[65];
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) r = YAN_IMAGE_ASSET_IO;
    else if (st.st_size < 0 || (uint64_t)st.st_size != e->bytes) r = YAN_IMAGE_ASSET_ASSET_CORRUPT;
    else r = read_exact_eof(fd, e->bytes, true, c, &buf);
    if (close(fd) != 0 && r == YAN_IMAGE_ASSET_OK) r = YAN_IMAGE_ASSET_IO;
    if (r == YAN_IMAGE_ASSET_OK && (!yan_image_magic_valid(e->kind, buf, e->bytes) || !sha256_hex(buf, e->bytes, hex) || memcmp(hex, e->sha256, 64u) != 0)) r = YAN_IMAGE_ASSET_ASSET_CORRUPT;
    if (r != YAN_IMAGE_ASSET_OK || out_data == NULL) { free(buf); return r; } *out_data = buf; return YAN_IMAGE_ASSET_OK;
}
static int fsync_parent_path(const char *path) { char *dup = strdup(path); if (dup == NULL) return -1; int fd = open(dirname(dup), O_RDONLY | O_DIRECTORY | O_CLOEXEC); free(dup); if (fd < 0) return -1; int rc = fsync(fd); (void)close(fd); return rc; }
static YanImageAssetResult write_sidecar_file(const char *resolved, const char *name, const uint8_t *bytes, uint32_t len, bool is_repair, SidecarDirs *d, dev_t *fdev, ino_t *fino, bool *committed) {
    YanImageAssetResult r = open_sidecar(resolved, true, d); if (r != YAN_IMAGE_ASSET_OK) return r;
    char tmp[64]; int fd = -1; struct stat st;
    for (unsigned i = 0; i < 64u && fd < 0; ++i) {
        snprintf(tmp, sizeof tmp, ".tmp.%lx.%u", (unsigned long)getpid(), i);
        fd = openat(d->img_fd, tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
        if (fd < 0 && errno != EEXIST) { int e = errno; (void)rollback_sidecar(d, NULL, false, 0, 0); return map_errno(e); }
    }
    if (fd < 0) { (void)rollback_sidecar(d, NULL, false, 0, 0); return YAN_IMAGE_ASSET_IO; }
    for (uint32_t off = 0u; off < len; ) { ssize_t put = write(fd, bytes + off, len - off); if (put < 0 && errno == EINTR) continue; if (put <= 0) { r = put < 0 ? map_errno(errno) : YAN_IMAGE_ASSET_IO; break; } off += (uint32_t)put; }
    if (r == YAN_IMAGE_ASSET_OK && fsync(fd) != 0) r = map_errno(errno);
    if (r == YAN_IMAGE_ASSET_OK && fstat(fd, &st) != 0) r = YAN_IMAGE_ASSET_IO;
    if (close(fd) != 0 && r == YAN_IMAGE_ASSET_OK) r = YAN_IMAGE_ASSET_IO;
    if (r != YAN_IMAGE_ASSET_OK) { (void)unlinkat(d->img_fd, tmp, 0); (void)rollback_sidecar(d, NULL, false, 0, 0); return r; }
    *fdev = st.st_dev; *fino = st.st_ino;
    if (renameat(d->img_fd, tmp, d->img_fd, name) != 0) { int e = errno; (void)unlinkat(d->img_fd, tmp, 0); (void)rollback_sidecar(d, NULL, false, 0, 0); return map_errno(e); }
    if (is_repair) *committed = true;
    bool dir_ok = fsync(d->img_fd) == 0 && (!d->created_img || fsync(d->assets_fd) == 0) && (!d->created_assets || fsync_parent_path(d->assets_path) == 0);
    if (!dir_ok) { if (is_repair) close_sidecar(d); else (void)rollback_sidecar(d, name, true, *fdev, *fino); return YAN_IMAGE_ASSET_IO; } return YAN_IMAGE_ASSET_OK;
}
static YanImageAssetResult load_snapshot(const char *image, const uint8_t *expected_source, const volatile sig_atomic_t *cancel, char **resolved_out, YanImageEntry **items_out, uint32_t *count_out, uint8_t digest[32]) {
    uint8_t exp[32] = {0}; bool has_exp = expected_source != NULL, exists = false; if (has_exp) memcpy(exp, expected_source, 32u);
    *resolved_out = NULL; *items_out = NULL; *count_out = 0u; if (cancelled(cancel)) return YAN_IMAGE_ASSET_IO;
    char *resolved = NULL; YanImageAssetResult r = resolve_image(image, &resolved); if (r != YAN_IMAGE_ASSET_OK) return r;
    YanImageEntry *items = calloc(YAN_IMAGE_INDEX_MAX, sizeof *items); if (items == NULL) { free(resolved); return YAN_IMAGE_ASSET_NOSPACE; }
    YanSemanticPosix a; memset(&a, 0, sizeof a); a.image_fd = a.index_fd = -1;
    r = open_resolved(resolved, &a); if (r == YAN_IMAGE_ASSET_OK) r = digest_adapter(&a, cancel, digest);
    if (r == YAN_IMAGE_ASSET_OK && has_exp && memcmp(exp, digest, 32u) != 0) r = YAN_IMAGE_ASSET_STALE;
    if (r == YAN_IMAGE_ASSET_OK) r = load_index(&a.fs, cancel, items, count_out, &exists, NULL, NULL);
    YanSemanticResult cl = yan_semantic_posix_cleanup(&a); if (r == YAN_IMAGE_ASSET_OK && cl != YAN_SEMANTIC_OK) r = map_semantic(cl);
    if (r != YAN_IMAGE_ASSET_OK) { free(items); free(resolved); return r; }
    *resolved_out = resolved; *items_out = items; return YAN_IMAGE_ASSET_OK;
}
static YanImageAssetResult check_post(const char *resolved, const uint8_t expected[32], const volatile sig_atomic_t *c) { uint8_t after[32]; YanImageAssetResult r = digest_resolved(resolved, c, after); return (r == YAN_IMAGE_ASSET_OK && memcmp(expected, after, 32u) != 0) ? YAN_IMAGE_ASSET_STALE : r; }
YanImageAssetResult yan_image_assets_list(const char *image, uint32_t offset, const uint8_t *expected_source, const volatile sig_atomic_t *cancel, YanImageAssetList *out) {
    uint8_t exp[32] = {0}, digest[32] = {0}; bool has_exp = expected_source != NULL; if (has_exp) memcpy(exp, expected_source, 32u);
    if (out != NULL) memset(out, 0, sizeof *out);
    if (image == NULL || image[0] == '\0' || out == NULL || offset > YAN_IMAGE_INDEX_MAX || (offset > 0u && !has_exp)) return YAN_IMAGE_ASSET_INVALID;
    char *resolved = NULL; YanImageEntry *items = NULL; uint32_t count = 0u;
    YanImageAssetResult r = load_snapshot(image, has_exp ? exp : NULL, cancel, &resolved, &items, &count, digest);
    if (r == YAN_IMAGE_ASSET_OK && offset > count) r = YAN_IMAGE_ASSET_INVALID;
    if (r == YAN_IMAGE_ASSET_OK) r = check_post(resolved, digest, cancel);
    if (r == YAN_IMAGE_ASSET_OK) {
        uint32_t rem = count - offset; memcpy(out->source_sha256, digest, 32u); out->total = count; out->offset = offset;
        out->shown = rem > YAN_IMAGE_LIST_PAGE_MAX ? YAN_IMAGE_LIST_PAGE_MAX : rem; out->complete = (offset + out->shown == count); out->next_offset = offset + out->shown;
        for (uint32_t i = 0; i < out->shown; ++i) { const YanImageEntry *e = &items[offset + i]; memcpy(out->images[i].name, e->name, 32u); out->images[i].bytes = e->bytes; memcpy(out->images[i].sha256, e->sha256, 65u); out->images[i].mime_type = yan_image_mime_type(e->kind); }
    }
    free(items); free(resolved); return r;
}
YanImageAssetResult yan_image_assets_read(const char *image, const char *name, const uint8_t *expected_source, const volatile sig_atomic_t *cancel, YanImageAssetRead *out) {
    size_t nl = name != NULL ? strlen(name) : 0u;
    if (image == NULL || image[0] == '\0' || name == NULL || out == NULL || nl > YAN_IMAGE_NAME_MAX || yan_image_name_kind((const uint8_t *)name, (uint32_t)nl) == YAN_IMAGE_NONE) { if (out != NULL) memset(out, 0, sizeof *out); return YAN_IMAGE_ASSET_INVALID; }
    uint8_t exp[32] = {0}, digest[32] = {0}, *data = NULL; bool has_exp = expected_source != NULL; if (has_exp) memcpy(exp, expected_source, 32u);
    char ncopy[32] = {0}, *resolved = NULL; YanImageEntry *items = NULL; uint32_t count = 0u; int idx = -1;
    memcpy(ncopy, name, nl); memset(out, 0, sizeof *out);
    YanImageAssetResult r = load_snapshot(image, has_exp ? exp : NULL, cancel, &resolved, &items, &count, digest);
    if (r == YAN_IMAGE_ASSET_OK && (idx = find_entry(items, count, ncopy)) < 0) r = YAN_IMAGE_ASSET_NOT_FOUND;
    if (r == YAN_IMAGE_ASSET_OK) r = verify_sidecar(resolved, &items[idx], cancel, &data);
    if (r == YAN_IMAGE_ASSET_OK) r = check_post(resolved, digest, cancel);
    if (r == YAN_IMAGE_ASSET_OK) { memcpy(out->source_sha256, digest, 32u); memcpy(out->name, items[idx].name, 32u); out->bytes = items[idx].bytes; memcpy(out->sha256, items[idx].sha256, 65u); out->mime_type = yan_image_mime_type(items[idx].kind); out->data = data; data = NULL; }
    free(data); free(items); free(resolved); return r;
}
static YanImageAssetResult build_index(const YanImageEntry *items, uint32_t count, const char *name, uint32_t bytes, const char sha[65], uint8_t **out, uint32_t *out_len) {
    size_t cap = ((size_t)count + 1u) * 105u + 1u, pos = 0u; uint8_t *buf = malloc(cap); if (buf == NULL) return YAN_IMAGE_ASSET_NOSPACE;
    bool ins = false;
    for (uint32_t i = 0; i <= count; ++i) {
        if (!ins && (i == count || strcmp(name, items[i].name) < 0)) { int n = snprintf((char *)buf + pos, cap - pos, "%s %u %s\n", name, bytes, sha); if (n < 0 || (size_t)n >= cap - pos) { free(buf); return YAN_IMAGE_ASSET_IO; } pos += (size_t)n; ins = true; }
        if (i < count) { int n = snprintf((char *)buf + pos, cap - pos, "%s %u %s\n", items[i].name, items[i].bytes, items[i].sha256); if (n < 0 || (size_t)n >= cap - pos) { free(buf); return YAN_IMAGE_ASSET_IO; } pos += (size_t)n; }
    }
    *out = buf; *out_len = (uint32_t)pos; return YAN_IMAGE_ASSET_OK;
}
static YanImageAssetResult read_import_src(const char *dir, const char *sname, const char *name, uint8_t **bytes, uint32_t *len, YanImageKind *kind, char sha[65]) {
    int dfd = open(dir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK); if (dfd < 0) { struct stat ls; int e = errno; return (e == ENOENT || (e == ENOTDIR && lstat(dir, &ls) != 0 && (errno == ENOENT || errno == ENOTDIR))) ? YAN_IMAGE_ASSET_NOT_FOUND : YAN_IMAGE_ASSET_IO; }
    int sfd = openat(dfd, sname, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK), oe = sfd < 0 ? errno : 0; (void)close(dfd);
    if (sfd < 0) return oe == ENOENT ? YAN_IMAGE_ASSET_NOT_FOUND : YAN_IMAGE_ASSET_IO;
    struct stat st; YanImageAssetResult r = YAN_IMAGE_ASSET_OK;
    if (fstat(sfd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0) r = YAN_IMAGE_ASSET_IO;
    else if (st.st_size == 0) r = YAN_IMAGE_ASSET_INVALID_IMAGE;
    else if ((uint64_t)st.st_size > YAN_IMAGE_MAX_BYTES) r = YAN_IMAGE_ASSET_TOO_LARGE;
    else r = read_exact_eof(sfd, (uint32_t)st.st_size, false, NULL, bytes);
    if (close(sfd) != 0 && r == YAN_IMAGE_ASSET_OK) r = YAN_IMAGE_ASSET_IO;
    if (r == YAN_IMAGE_ASSET_OK) {
        *len = (uint32_t)st.st_size; YanImageResult vr = yan_image_validate_blob((const uint8_t *)name, (uint32_t)strlen(name), *bytes, *len, kind);
        if (vr != YAN_IMAGE_OK) r = vr == YAN_IMAGE_TOO_LARGE ? YAN_IMAGE_ASSET_TOO_LARGE : YAN_IMAGE_ASSET_INVALID_IMAGE;
        else if (!sha256_hex(*bytes, *len, sha)) r = YAN_IMAGE_ASSET_IO;
    }
    if (r != YAN_IMAGE_ASSET_OK) { free(*bytes); *bytes = NULL; *len = 0u; } return r;
}
YanImageAssetResult yan_image_assets_import(const YanImageImportOptions *o, YanImageImportResult *out) {
    if (out != NULL) memset(out, 0, sizeof *out);
    if (o == NULL || out == NULL || o->image == NULL || o->image[0] == '\0' || o->source_name == NULL || o->name == NULL || (!o->dry_run && !o->has_expected_source)) return YAN_IMAGE_ASSET_INVALID;
    size_t snl = strlen(o->source_name), nl = strlen(o->name);
    if (snl > YAN_IMAGE_NAME_MAX || !yan_note_name_valid((const uint8_t *)o->source_name, (uint32_t)snl) || nl > YAN_IMAGE_NAME_MAX || yan_image_name_kind((const uint8_t *)o->name, (uint32_t)nl) == YAN_IMAGE_NONE) return YAN_IMAGE_ASSET_INVALID;
    if (o->import_dir == NULL || o->import_dir[0] == '\0') return YAN_IMAGE_ASSET_DEPENDENCY;
    char *resolved = NULL; YanImageAssetResult r = resolve_image(o->image, &resolved); if (r != YAN_IMAGE_ASSET_OK) return r;
    int lock_fd = -1; YanFsResult lr = yan_image_lock_resolved(resolved, o->dry_run ? LOCK_SH : LOCK_EX, &lock_fd, NULL); if (lr != YAN_FS_OK) { free(resolved); return map_fs(lr); }
    uint8_t *src = NULL, *old_idx = NULL, *new_idx = NULL, digest[32] = {0}; uint32_t src_len = 0u, old_len = 0u, new_len = 0u, count = 0u, used = 0u, cap = 0u;
    YanImageKind kind = YAN_IMAGE_NONE; char sha[65] = {0}; YanImageEntry *items = NULL; bool exists = false, committed = false;
    YanSemanticPosix a; memset(&a, 0, sizeof a); a.image_fd = a.index_fd = -1;
    r = read_import_src(o->import_dir, o->source_name, o->name, &src, &src_len, &kind, sha);
    if (r == YAN_IMAGE_ASSET_OK) r = open_resolved(resolved, &a);
    if (r == YAN_IMAGE_ASSET_OK) r = digest_adapter(&a, NULL, digest);
    if (r == YAN_IMAGE_ASSET_OK && (items = calloc(YAN_IMAGE_INDEX_MAX, sizeof *items)) == NULL) r = YAN_IMAGE_ASSET_NOSPACE;
    if (r == YAN_IMAGE_ASSET_OK) r = load_index(&a.fs, NULL, items, &count, &exists, &old_idx, &old_len);
    for (uint32_t cur = 0u; r == YAN_IMAGE_ASSET_OK && !exists; ++used) { YanFsInfo fi; YanFsResult fr = yan_fs_list(&a.fs, &cur, &fi); if (fr == YAN_FS_END) break; if (fr != YAN_FS_OK) r = map_fs(fr); }
    cap = a.fs.entry_capacity; YanSemanticResult cl = yan_semantic_posix_cleanup(&a); if (r == YAN_IMAGE_ASSET_OK && cl != YAN_SEMANTIC_OK) r = map_semantic(cl);
    if (r == YAN_IMAGE_ASSET_OK) {
        int idx = find_entry(items, count, o->name); bool same = idx >= 0 && items[idx].bytes == src_len && memcmp(items[idx].sha256, sha, 64u) == 0;
        YanImageAssetResult sc = same ? verify_sidecar(resolved, &items[idx], NULL, NULL) : YAN_IMAGE_ASSET_NOT_FOUND;
        if (same && sc == YAN_IMAGE_ASSET_OK) { out->unchanged = true; memcpy(out->source_sha256, digest, 32u); }
        else if (o->has_expected_source && memcmp(o->expected_source, digest, 32u) != 0) r = YAN_IMAGE_ASSET_STALE;
        else if (idx >= 0) {
            if (!same) r = YAN_IMAGE_ASSET_EXISTS; else if (sc != YAN_IMAGE_ASSET_ASSET_MISSING) r = sc;
            else { out->repaired_asset = true; memcpy(out->source_sha256, digest, 32u); if (!o->dry_run) { SidecarDirs d; dev_t fd0 = 0; ino_t fi0 = 0; r = write_sidecar_file(resolved, o->name, src, src_len, true, &d, &fd0, &fi0, &committed); if (r == YAN_IMAGE_ASSET_OK) close_sidecar(&d); } }
        } else if (count >= YAN_IMAGE_INDEX_MAX) r = YAN_IMAGE_ASSET_IMAGE_LIMIT;
        else if (!exists && used >= cap) r = YAN_IMAGE_ASSET_DIRECTORY_FULL;
        else if ((r = build_index(items, count, o->name, src_len, sha, &new_idx, &new_len)) == YAN_IMAGE_ASSET_OK) {
            if (o->dry_run) memcpy(out->source_sha256, digest, 32u);
            else {
                SidecarDirs d; dev_t fd0 = 0; ino_t fi0 = 0; r = write_sidecar_file(resolved, o->name, src, src_len, false, &d, &fd0, &fi0, &committed);
                if (r == YAN_IMAGE_ASSET_OK) {
                    YanFsResult wr = yan_image_write_raw_locked(resolved, exists, YAN_IMAGE_INDEX_NAME, new_idx, new_len, &committed);
                    if (wr != YAN_FS_OK) { bool rb = committed || rollback_sidecar(&d, o->name, true, fd0, fi0); if (committed) close_sidecar(&d); r = rb ? map_fs(wr) : YAN_IMAGE_ASSET_IO; }
                    else { close_sidecar(&d); r = digest_resolved(resolved, NULL, out->source_sha256); }
                }
            }
        }
    }
    if (r == YAN_IMAGE_ASSET_OK) {
        out->dry_run = o->dry_run; out->committed = committed; out->index_existed = exists; memcpy(out->name, o->name, nl); out->bytes = src_len; memcpy(out->sha256, sha, 65u); out->mime_type = yan_image_mime_type(kind); out->has_previous_source = true; memcpy(out->previous_source_sha256, digest, 32u);
        if (o->dry_run) {
            out->old_index = old_idx; out->old_index_len = old_len; old_idx = NULL;
            if (new_idx != NULL) { out->new_index = new_idx; out->new_index_len = new_len; new_idx = NULL; }
            else if ((out->new_index = malloc((size_t)old_len + 1u)) != NULL) { memcpy(out->new_index, out->old_index, (size_t)old_len + 1u); out->new_index_len = old_len; }
            else { r = YAN_IMAGE_ASSET_NOSPACE; yan_image_assets_import_free(out); }
        }
    } else { memset(out, 0, sizeof *out); out->committed = committed; }
    free(new_idx); free(old_idx); free(items); free(src); (void)close(lock_fd); free(resolved); return r;
}
