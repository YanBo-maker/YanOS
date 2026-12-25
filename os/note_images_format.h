#ifndef YAN_OS_NOTE_IMAGES_FORMAT_H
#define YAN_OS_NOTE_IMAGES_FORMAT_H
#include "note_blocks_format.h"
#include "note_metadata_format.h"
#include <stdbool.h>
#include <stdint.h>
#define YAN_IMAGE_MAX_BYTES UINT32_C(1048576)
#define YAN_IMAGE_INDEX_MAX UINT32_C(1024)
#define YAN_IMAGE_NAME_MAX UINT32_C(31)
#define YAN_IMAGE_SHA256_LEN UINT32_C(64)
#define YAN_IMAGE_INDEX_NAME "img.index"
typedef enum { YAN_IMAGE_NONE = 0, YAN_IMAGE_PNG, YAN_IMAGE_JPEG, YAN_IMAGE_WEBP, YAN_IMAGE_GIF } YanImageKind;
typedef enum {
    YAN_IMAGE_OK = 0, YAN_IMAGE_INVALID, YAN_IMAGE_INVALID_IMAGE, YAN_IMAGE_TOO_LARGE, YAN_IMAGE_INDEX,
    YAN_IMAGE_LIMIT, YAN_IMAGE_BUSY, YAN_IMAGE_STOPPED, YAN_IMAGE_METADATA, YAN_IMAGE_BLOCK_FORMAT,
    YAN_IMAGE_AMBIGUOUS, YAN_IMAGE_BLOCK_LIMIT, YAN_IMAGE_INVALID_TEXT, YAN_IMAGE_NOT_MOUNTED,
    YAN_IMAGE_FAULTED, YAN_IMAGE_NOT_FOUND, YAN_IMAGE_IO, YAN_IMAGE_PROTOCOL, YAN_IMAGE_CORRUPT, YAN_IMAGE_UNSUPPORTED
} YanImageResult;
typedef struct { char name[32]; uint32_t bytes; YanImageKind kind; char sha256[65]; } YanImageEntry;
typedef struct { char target[32]; uint32_t line, start, end; } YanImageRef;
typedef bool (*YanImageIndexSink)(void *ctx, const YanImageEntry *entry);
typedef bool (*YanImageRefSink)(void *ctx, const YanImageRef *ref);
typedef struct {
    uint32_t initialized, count; YanImageResult result;
    uint8_t line[104], prev_name[32], line_len, prev_len;
    bool has_prev, finished, busy; YanImageIndexSink sink; void *ctx;
} YanImageIndexParser;
typedef struct {
    uint32_t initialized, offset, start; uint64_t line; YanImageResult result;
    uint8_t state, name_len; bool finished, busy; char name[32]; YanImageRefSink sink; void *ctx;
} YanImageRefParser;
YanImageKind yan_image_name_kind(const uint8_t *name, uint32_t len);
const char *yan_image_mime_type(YanImageKind kind);
bool yan_image_magic_valid(YanImageKind kind, const uint8_t *bytes, uint32_t len);
YanImageResult yan_image_validate_blob(const uint8_t *n, uint32_t nl, const uint8_t *b, uint32_t bl, YanImageKind *out);
const char *yan_image_result_name(YanImageResult result);
YanImageResult yan_image_index_init(YanImageIndexParser *p, YanImageIndexSink s, void *ctx);
YanImageResult yan_image_index_feed(YanImageIndexParser *p, const uint8_t *b, uint32_t len);
YanImageResult yan_image_index_finish(YanImageIndexParser *p);
YanImageResult yan_image_ref_init(YanImageRefParser *p, uint32_t off, uint32_t line, YanImageRefSink s, void *ctx);
YanImageResult yan_image_ref_feed(YanImageRefParser *p, const uint8_t *b, uint32_t len);
YanImageResult yan_image_ref_finish(YanImageRefParser *p);
#endif
