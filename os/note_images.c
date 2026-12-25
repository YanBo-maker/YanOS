#include "note_images.h"
#include "note_metadata_format_internal.h"
#include "memory.h"
#include <stddef.h>
static bool span_ok(const void *p, size_t n) { return (p != NULL || n == 0u) && n <= UINTPTR_MAX - (uintptr_t)p; }
static bool overlap(const void *a, size_t an, const void *b, size_t bn)
{ return an != 0u && bn != 0u && (uintptr_t)a < (uintptr_t)b + bn && (uintptr_t)b < (uintptr_t)a + an; }
static bool bad_span(const YanImageContext *c, const void *p, size_t n)
{ return !span_ok(p, n) || overlap(p, n, c, sizeof *c) || overlap(p, n, c->fs, sizeof *c->fs); }
static bool eq32(const char a[32], const char b[32])
{ for (uint32_t i = 0u; i < 32u; ++i) { if (a[i] != b[i]) return false; if (a[i] == '\0') return true; } return true; }
static YanImageResult map_fs(YanFsResult r)
{
    switch (r) { case YAN_FS_OK: return YAN_IMAGE_OK; case YAN_FS_INVALID: return YAN_IMAGE_INVALID; case YAN_FS_BUSY: return YAN_IMAGE_BUSY;
    case YAN_FS_NOT_MOUNTED: return YAN_IMAGE_NOT_MOUNTED; case YAN_FS_FAULTED: return YAN_IMAGE_FAULTED; case YAN_FS_NOT_FOUND: return YAN_IMAGE_NOT_FOUND;
    case YAN_FS_IO: return YAN_IMAGE_IO; case YAN_FS_CORRUPT: return YAN_IMAGE_CORRUPT; case YAN_FS_UNSUPPORTED: return YAN_IMAGE_UNSUPPORTED; default: return YAN_IMAGE_PROTOCOL; }
}
static YanImageResult map_blk(YanBlockResult r)
{
    switch (r) { case YAN_BLOCK_OK: return YAN_IMAGE_OK; case YAN_BLOCK_INVALID: return YAN_IMAGE_INVALID; case YAN_BLOCK_INVALID_TEXT: return YAN_IMAGE_INVALID_TEXT;
    case YAN_BLOCK_METADATA: return YAN_IMAGE_METADATA; case YAN_BLOCK_FORMAT: return YAN_IMAGE_BLOCK_FORMAT;
    case YAN_BLOCK_AMBIGUOUS: return YAN_IMAGE_AMBIGUOUS; case YAN_BLOCK_LIMIT: return YAN_IMAGE_BLOCK_LIMIT; default: return YAN_IMAGE_PROTOCOL; }
}
static YanImageResult fs_ok(const YanFs *fs, bool m)
{ return !fs->initialized ? YAN_IMAGE_INVALID : (fs->busy ? YAN_IMAGE_BUSY : (fs->state == YAN_FS_STATE_FAULTED ? YAN_IMAGE_FAULTED : ((!m || fs->state == YAN_FS_MOUNTED) ? YAN_IMAGE_OK : YAN_IMAGE_NOT_MOUNTED))); }
YanImageResult yan_images_init(YanImageContext *c, YanFs *fs)
{
    if (!span_ok(c, sizeof *c) || !span_ok(fs, sizeof *fs) || overlap(c, sizeof *c, fs, sizeof *fs)) return YAN_IMAGE_INVALID;
    if (c->busy) return YAN_IMAGE_BUSY;
    YanImageResult r = fs_ok(fs, false); if (r == YAN_IMAGE_OK) { c->fs = fs; c->initialized = true; c->busy = false; } return r;
}
static YanImageResult read_exact(YanImageContext *c, const char *name, uint32_t off, uint32_t len)
{ uint32_t got = 0u; YanImageResult r = map_fs(yan_fs_read(c->fs, name, off, c->buffer, len, &got)); return r != YAN_IMAGE_OK ? r : (got == len ? YAN_IMAGE_OK : YAN_IMAGE_PROTOCOL); }
static bool collect_ref(void *ctx, const YanImageRef *ref)
{
    YanImageContext *c = ctx; ++c->total;
    if (c->row_count < YAN_IMAGE_REFS_SHOWN) {
        YanImageRow *row = &c->rows[c->row_count++]; memset(row, 0, sizeof *row);
        memcpy(row->source, c->current_file, 32u); memcpy(row->target, ref->target, 32u);
        row->line = ref->line; row->start = ref->start; row->end = ref->end;
        row->has_source_id = c->block_parser.block_count != 0u;
        if (row->has_source_id) memcpy(row->source_id, c->block_parser.blocks[c->block_parser.block_count - 1u].id, 32u);
    }
    return true;
}
static bool match_index(void *ctx, const YanImageEntry *e)
{
    YanImageContext *c = ctx;
    for (uint32_t i = 0u; i < c->row_count; ++i)
        if (!c->rows[i].registered && eq32(c->rows[i].target, e->name)) { c->rows[i].registered = true; c->rows[i].bytes = e->bytes; memcpy(c->rows[i].sha256, e->sha256, 65u); }
    return true;
}
static YanImageResult feed_body(YanImageContext *c, const uint8_t *buf, uint32_t len)
{
    static const uint8_t lf = (uint8_t)'\n'; YanImageResult r = YAN_IMAGE_OK;
    for (uint32_t pos = 0u; r == YAN_IMAGE_OK && pos < len;) {
        uint32_t nl = pos; while (nl < len && buf[nl] != lf) ++nl;
        if (nl != pos) {
            r = yan_image_ref_feed(&c->ref_parser, buf + pos, nl - pos);
            if (r == YAN_IMAGE_OK) r = map_blk(yan_block_parser_feed(&c->block_parser, buf + pos, nl - pos));
        }
        if (r == YAN_IMAGE_OK && nl < len) {
            r = yan_image_ref_feed(&c->ref_parser, &lf, 1u);
            if (r == YAN_IMAGE_OK) r = map_blk(yan_block_parser_feed(&c->block_parser, &lf, 1u));
        }
        pos = nl + (nl < len ? 1u : 0u);
    }
    return r;
}
static YanImageResult stream_chunks(YanImageContext *c, const char *name, uint32_t off, uint32_t end, int mode)
{
    YanImageResult r = YAN_IMAGE_OK;
    for (; r == YAN_IMAGE_OK && off < end;) {
        uint32_t take = end - off > sizeof c->buffer ? (uint32_t)sizeof c->buffer : end - off;
        r = read_exact(c, name, off, take); if (r != YAN_IMAGE_OK) break;
        r = mode == 0 ? map_blk(yan_block_text_feed(&c->text, c->buffer, take)) : (mode == 1 ? feed_body(c, c->buffer, take) : yan_image_index_feed(&c->index_parser, c->buffer, take));
        off += take;
    }
    return r;
}
static YanImageResult scan_note(YanImageContext *c, const char *name)
{
    YanFsInfo file; YanImageResult r = map_fs(yan_fs_stat(c->fs, name, &file)); if (r != YAN_IMAGE_OK) return r;
    bool buffered = file.size_bytes <= sizeof c->buffer;
    r = map_blk(yan_block_text_init(&c->text));
    if (r == YAN_IMAGE_OK) { r = stream_chunks(c, name, 0u, file.size_bytes, 0); }
    if (r == YAN_IMAGE_OK) { r = map_blk(yan_block_text_finish(&c->text)); }
    if (r != YAN_IMAGE_OK) { return r; }
    uint32_t pre = buffered ? file.size_bytes : (uint32_t)sizeof c->buffer, body = 0u, fl = 1u;
    if (!buffered) { r = read_exact(c, name, 0u, pre); if (r != YAN_IMAGE_OK) { return r; } }
    YanNoteResult nr = yan_note_body_offset(c->buffer, pre, &body, &c->metadata_workspace);
    if (nr != YAN_NOTE_OK) return nr == YAN_NOTE_METADATA ? YAN_IMAGE_METADATA : YAN_IMAGE_PROTOCOL;
    for (uint32_t i = 0u; i < body; ++i) if (c->buffer[i] == (uint8_t)'\n') ++fl;
    r = map_blk(yan_block_parser_init(&c->block_parser, body, fl, NULL, NULL));
    if (r == YAN_IMAGE_OK) { r = yan_image_ref_init(&c->ref_parser, body, fl, collect_ref, c); }
    if (r == YAN_IMAGE_OK) { r = buffered ? feed_body(c, c->buffer + body, file.size_bytes - body) : stream_chunks(c, name, body, file.size_bytes, 1); }
    if (r == YAN_IMAGE_OK) { r = map_blk(yan_block_parser_finish(&c->block_parser)); }
    return r == YAN_IMAGE_OK ? yan_image_ref_finish(&c->ref_parser) : r;
}
YanImageResult yan_images_query(YanImageContext *c, const char *name, YanImageRowFn sink, void *opaque, YanImageSummary *summary)
{
    if (!span_ok(c, sizeof *c) || !c->initialized) { return YAN_IMAGE_INVALID; }
    if (c->busy) { return YAN_IMAGE_BUSY; }
    if (!span_ok(c->fs, sizeof *c->fs) || overlap(c, sizeof *c, c->fs, sizeof *c->fs)) { return YAN_IMAGE_INVALID; }
    YanImageResult st = fs_ok(c->fs, true); if (st != YAN_IMAGE_OK) return st;
    size_t sn = summary != NULL ? sizeof *summary : 0u;
    if (sink == NULL || bad_span(c, summary, sn) || (opaque != NULL && bad_span(c, opaque, 1u))) return YAN_IMAGE_INVALID;
    char key[32] = {0}; uint32_t n = 0u;
    for (; n < 32u; ++n) {
        const void *at = (const void *)((uintptr_t)name + n);
        if ((uintptr_t)name > UINTPTR_MAX - n || bad_span(c, at, 1u) || overlap(at, 1u, summary, sn)) return YAN_IMAGE_INVALID;
        key[n] = name[n]; if (key[n] == '\0') break;
    }
    if (n == 32u || !yan_note_name_valid((const uint8_t *)key, n)) return YAN_IMAGE_INVALID;
    c->busy = true; c->total = 0u; c->row_count = 0u; memcpy(c->current_file, key, 32u);
    YanImageResult r = scan_note(c, key);
    if (r == YAN_IMAGE_OK) {
        YanFsInfo idx; YanFsResult sr = yan_fs_stat(c->fs, YAN_IMAGE_INDEX_NAME, &idx);
        if (sr == YAN_FS_OK) {
            r = yan_image_index_init(&c->index_parser, match_index, c);
            if (r == YAN_IMAGE_OK) r = stream_chunks(c, YAN_IMAGE_INDEX_NAME, 0u, idx.size_bytes, 2);
            if (r == YAN_IMAGE_OK) r = yan_image_index_finish(&c->index_parser);
        } else if (sr != YAN_FS_NOT_FOUND) r = map_fs(sr);
    }
    for (uint32_t i = 0u; r == YAN_IMAGE_OK && i < c->row_count; ++i) { if (!sink(opaque, &c->rows[i])) { r = YAN_IMAGE_STOPPED; } }
    if (r == YAN_IMAGE_OK && summary != NULL) { summary->total = c->total; summary->shown = c->row_count; } c->busy = false; return r;
}
