#include "note_images_format.h"
#include "memory.h"
#include <stddef.h>
#define IMG_IDX_MAGIC UINT32_C(0x494d4958)
#define IMG_REF_MAGIC UINT32_C(0x494d5246)
enum { IMG_SEEK = 0, IMG_OPEN1, IMG_OPEN2, IMG_NAME, IMG_CLOSE };
static bool span_ok(const void *p, uint64_t n) { return (p != NULL || n == 0u) && n <= (uint64_t)(UINTPTR_MAX - (uintptr_t)p); }
static bool overlap(const void *a, uint64_t an, const void *b, uint64_t bn)
{ return an != 0u && bn != 0u && (uintptr_t)a < (uintptr_t)b + (uintptr_t)bn && (uintptr_t)b < (uintptr_t)a + (uintptr_t)an; }
static bool has_ext(const uint8_t *s, uint32_t n, const char *e, uint32_t l) { return n > l && memcmp(s + n - l, e, l) == 0; }
static bool is_ref_name(const uint8_t *s, uint32_t n) { return yan_note_name_valid(s, n) && !(n == 9u && memcmp(s, YAN_IMAGE_INDEX_NAME, 9u) == 0); }
static bool name_byte(uint8_t b) { return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9') || b == '.' || b == '_' || b == '-'; }
static YanImageResult pstate(const void *p, uint64_t sz, bool is_idx)
{
    if (!span_ok(p, sz)) return YAN_IMAGE_INVALID;
    if (is_idx) { const YanImageIndexParser *x = p; return x->initialized != IMG_IDX_MAGIC ? YAN_IMAGE_INVALID : (x->busy ? YAN_IMAGE_BUSY : (x->result != YAN_IMAGE_OK ? x->result : (x->finished ? YAN_IMAGE_INVALID : YAN_IMAGE_OK))); }
    const YanImageRefParser *x = p; return x->initialized != IMG_REF_MAGIC ? YAN_IMAGE_INVALID : (x->busy ? YAN_IMAGE_BUSY : (x->result != YAN_IMAGE_OK ? x->result : (x->finished ? YAN_IMAGE_INVALID : YAN_IMAGE_OK)));
}
YanImageKind yan_image_name_kind(const uint8_t *name, uint32_t len)
{
    if (!span_ok(name, len) || !is_ref_name(name, len)) return YAN_IMAGE_NONE;
    if (has_ext(name, len, ".png", 4u)) return YAN_IMAGE_PNG;
    if (has_ext(name, len, ".jpg", 4u) || has_ext(name, len, ".jpeg", 5u)) return YAN_IMAGE_JPEG;
    return has_ext(name, len, ".webp", 5u) ? YAN_IMAGE_WEBP : (has_ext(name, len, ".gif", 4u) ? YAN_IMAGE_GIF : YAN_IMAGE_NONE);
}
const char *yan_image_mime_type(YanImageKind k)
{ static const char *const m[] = {NULL, "image/png", "image/jpeg", "image/webp", "image/gif"}; return (unsigned)k < 5u ? m[k] : NULL; }
bool yan_image_magic_valid(YanImageKind k, const uint8_t *b, uint32_t len)
{
    static const uint8_t png[8] = {0x89u, 0x50u, 0x4eu, 0x47u, 0x0du, 0x0au, 0x1au, 0x0au};
    if (!span_ok(b, len)) return false;
    if (k == YAN_IMAGE_PNG) return len >= 8u && memcmp(b, png, 8u) == 0;
    if (k == YAN_IMAGE_JPEG) return len >= 3u && b[0] == 0xffu && b[1] == 0xd8u && b[2] == 0xffu;
    return k == YAN_IMAGE_WEBP ? (len >= 12u && memcmp(b, "RIFF", 4u) == 0 && memcmp(b + 8u, "WEBP", 4u) == 0)
        : (k == YAN_IMAGE_GIF && len >= 6u && (memcmp(b, "GIF87a", 6u) == 0 || memcmp(b, "GIF89a", 6u) == 0));
}
YanImageResult yan_image_validate_blob(const uint8_t *n, uint32_t nl, const uint8_t *b, uint32_t bl, YanImageKind *out)
{
    if (!span_ok(n, nl) || !span_ok(b, bl) || (out != NULL && (!span_ok(out, sizeof *out) ||
        overlap(n, nl, out, sizeof *out) || overlap(b, bl, out, sizeof *out)))) return YAN_IMAGE_INVALID;
    YanImageKind k = yan_image_name_kind(n, nl);
    if (k == YAN_IMAGE_NONE) return YAN_IMAGE_INVALID;
    if (bl == 0u) return YAN_IMAGE_INVALID_IMAGE;
    if (bl > YAN_IMAGE_MAX_BYTES) return YAN_IMAGE_TOO_LARGE;
    if (!yan_image_magic_valid(k, b, bl)) return YAN_IMAGE_INVALID_IMAGE;
    if (out != NULL) { *out = k; } return YAN_IMAGE_OK;
}
const char *yan_image_result_name(YanImageResult r)
{
    static const char *const t[] = {"OK", "INVALID", "INVALID_IMAGE", "TOO_LARGE", "IMAGE_INDEX", "IMAGE_LIMIT",
        "BUSY", "STOPPED", "METADATA", "BLOCK_FORMAT", "AMBIGUOUS", "LIMIT", "INVALID_TEXT", "NOT_MOUNTED",
        "FAULTED", "NOT_FOUND", "IO", "PROTOCOL", "CORRUPT", "UNSUPPORTED"};
    return (unsigned)r < sizeof t / sizeof t[0] ? t[r] : "INVALID";
}
static YanImageResult index_line(YanImageIndexParser *p)
{
    const uint8_t *s = p->line; uint32_t n = p->line_len, sp1 = 0u, sp2, bytes = 0u;
    while (sp1 < n && s[sp1] != (uint8_t)' ') ++sp1;
    YanImageKind kind = yan_image_name_kind(s, sp1);
    if (kind == YAN_IMAGE_NONE || sp1 >= n) return YAN_IMAGE_INDEX;
    sp2 = sp1 + 1u; while (sp2 < n && s[sp2] != (uint8_t)' ') ++sp2;
    if (sp2 == sp1 + 1u || sp2 - (sp1 + 1u) > 7u || sp2 >= n || s[sp1 + 1u] == (uint8_t)'0') return YAN_IMAGE_INDEX;
    for (uint32_t i = sp1 + 1u; i < sp2; ++i) { if (s[i] < '0' || s[i] > '9') return YAN_IMAGE_INDEX; bytes = bytes * 10u + (uint32_t)(s[i] - '0'); }
    if (bytes == 0u || bytes > YAN_IMAGE_MAX_BYTES || n - (sp2 + 1u) != YAN_IMAGE_SHA256_LEN) return YAN_IMAGE_INDEX;
    for (uint32_t i = sp2 + 1u; i < n; ++i) if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return YAN_IMAGE_INDEX;
    if (p->has_prev) {
        int cmp = memcmp(p->prev_name, s, p->prev_len < sp1 ? p->prev_len : sp1);
        if (cmp == 0) cmp = p->prev_len < sp1 ? -1 : (p->prev_len > sp1 ? 1 : 0);
        if (cmp >= 0) return YAN_IMAGE_INDEX;
    }
    if (p->count == YAN_IMAGE_INDEX_MAX) return YAN_IMAGE_LIMIT;
    YanImageEntry e; memset(&e, 0, sizeof e); memcpy(e.name, s, sp1); e.bytes = bytes; e.kind = kind;
    memcpy(e.sha256, s + sp2 + 1u, YAN_IMAGE_SHA256_LEN); memcpy(p->prev_name, s, sp1); p->prev_len = (uint8_t)sp1; p->has_prev = true; ++p->count;
    return (p->sink != NULL && !p->sink(p->ctx, &e)) ? YAN_IMAGE_STOPPED : YAN_IMAGE_OK;
}
YanImageResult yan_image_index_init(YanImageIndexParser *p, YanImageIndexSink s, void *ctx)
{
    if (!span_ok(p, sizeof *p)) return YAN_IMAGE_INVALID;
    if (p->initialized == IMG_IDX_MAGIC && p->busy) return YAN_IMAGE_BUSY;
    memset(p, 0, sizeof *p); p->initialized = IMG_IDX_MAGIC; p->sink = s; p->ctx = ctx; return YAN_IMAGE_OK;
}
YanImageResult yan_image_index_feed(YanImageIndexParser *p, const uint8_t *b, uint32_t len)
{
    YanImageResult st = pstate(p, sizeof *p, true); if (st != YAN_IMAGE_OK) return st;
    if (!span_ok(b, len) || overlap(b, len, p, sizeof *p)) return YAN_IMAGE_INVALID;
    p->busy = true;
    for (uint32_t i = 0u; i < len; ++i) {
        if (b[i] == (uint8_t)'\n') { p->result = index_line(p); p->line_len = 0u; if (p->result != YAN_IMAGE_OK) break; }
        else if (p->line_len == sizeof p->line) { p->result = YAN_IMAGE_INDEX; break; }
        else p->line[p->line_len++] = b[i];
    }
    p->busy = false; return p->result;
}
YanImageResult yan_image_index_finish(YanImageIndexParser *p)
{ YanImageResult st = pstate(p, sizeof *p, true); if (st != YAN_IMAGE_OK) return st; if (p->line_len != 0u) p->result = YAN_IMAGE_INDEX; else p->finished = true; return p->result; }
static void ref_reset(YanImageRefParser *p, uint8_t b)
{ p->state = b == (uint8_t)'!' ? IMG_OPEN1 : IMG_SEEK; p->start = p->offset; p->name_len = 0u; }
YanImageResult yan_image_ref_init(YanImageRefParser *p, uint32_t off, uint32_t line, YanImageRefSink s, void *ctx)
{
    if (!span_ok(p, sizeof *p)) return YAN_IMAGE_INVALID;
    if (p->initialized == IMG_REF_MAGIC && p->busy) return YAN_IMAGE_BUSY;
    if (line == 0u) return YAN_IMAGE_INVALID;
    memset(p, 0, sizeof *p); p->initialized = IMG_REF_MAGIC; p->offset = off; p->line = line; p->sink = s; p->ctx = ctx; return YAN_IMAGE_OK;
}
YanImageResult yan_image_ref_feed(YanImageRefParser *p, const uint8_t *b, uint32_t len)
{
    YanImageResult st = pstate(p, sizeof *p, false); if (st != YAN_IMAGE_OK) return st;
    if (!span_ok(b, len) || overlap(b, len, p, sizeof *p) || len > UINT32_MAX - p->offset) return YAN_IMAGE_INVALID;
    p->busy = true;
    for (uint32_t i = 0u; i < len; ++i) {
        uint8_t c = b[i];
        if (c == (uint8_t)'\n') { p->state = IMG_SEEK; p->name_len = 0u; ++p->line; }
        else if (p->state == IMG_SEEK) { if (c == (uint8_t)'!') ref_reset(p, c); }
        else if (p->state == IMG_OPEN1) { if (c == (uint8_t)'[') p->state = IMG_OPEN2; else ref_reset(p, c); }
        else if (p->state == IMG_OPEN2) { if (c == (uint8_t)'[') { p->state = IMG_NAME; p->name_len = 0u; } else ref_reset(p, c); }
        else if (p->state == IMG_NAME) {
            if (name_byte(c) && p->name_len < YAN_IMAGE_NAME_MAX) p->name[p->name_len++] = (char)c;
            else if (c == (uint8_t)']' && is_ref_name((const uint8_t *)p->name, p->name_len)) { p->name[p->name_len] = '\0'; p->state = IMG_CLOSE; }
            else ref_reset(p, c);
        } else if (c == (uint8_t)']') {
            p->state = IMG_SEEK;
            if (p->line > UINT32_MAX) { p->name_len = 0u; p->result = YAN_IMAGE_INVALID; break; }
            YanImageRef r; memset(&r, 0, sizeof r); memcpy(r.target, p->name, (size_t)p->name_len + 1u); p->name_len = 0u;
            r.line = (uint32_t)p->line; r.start = p->start; r.end = p->offset + 1u;
            if (p->sink != NULL && !p->sink(p->ctx, &r)) { p->result = YAN_IMAGE_STOPPED; break; }
        } else ref_reset(p, c);
        ++p->offset;
    }
    p->busy = false; return p->result;
}
YanImageResult yan_image_ref_finish(YanImageRefParser *p)
{ YanImageResult st = pstate(p, sizeof *p, false); if (st != YAN_IMAGE_OK) return st; p->finished = true; return YAN_IMAGE_OK; }
