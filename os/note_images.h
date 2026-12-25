#ifndef YAN_OS_NOTE_IMAGES_H
#define YAN_OS_NOTE_IMAGES_H
#include "note_images_format.h"
#include "yanfs.h"
#define YAN_IMAGE_REFS_SHOWN UINT32_C(20)
typedef struct {
    char source[32], source_id[32], target[32], sha256[65];
    uint32_t line, start, end, bytes;
    bool has_source_id, registered;
} YanImageRow;
typedef struct { uint64_t total; uint32_t shown; } YanImageSummary;
typedef bool (*YanImageRowFn)(void *ctx, const YanImageRow *row);
typedef struct {
    YanFs *fs; bool initialized, busy; uint8_t buffer[4096];
    YanNoteParseWorkspace metadata_workspace; YanBlockTextValidator text;
    YanBlockParser block_parser; YanImageRefParser ref_parser; YanImageIndexParser index_parser;
    YanImageRow rows[YAN_IMAGE_REFS_SHOWN]; char current_file[32];
    uint64_t total; uint32_t row_count;
} YanImageContext;
_Static_assert(sizeof(YanImageContext) <= 16384u, "image workspace exceeds 16 KiB");
YanImageResult yan_images_init(YanImageContext *c, YanFs *fs);
YanImageResult yan_images_query(YanImageContext *c, const char *name,
    YanImageRowFn sink, void *opaque, YanImageSummary *summary);
#endif
