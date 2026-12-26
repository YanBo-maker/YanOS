#ifndef YAN_HOST_IMAGE_ASSETS_H
#define YAN_HOST_IMAGE_ASSETS_H
#include "note_images_format.h"
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#define YAN_IMAGE_LIST_PAGE_MAX UINT32_C(20)
typedef enum {
    YAN_IMAGE_ASSET_OK = 0, YAN_IMAGE_ASSET_INVALID, YAN_IMAGE_ASSET_INVALID_IMAGE, YAN_IMAGE_ASSET_TOO_LARGE,
    YAN_IMAGE_ASSET_BUSY, YAN_IMAGE_ASSET_STALE, YAN_IMAGE_ASSET_EXISTS, YAN_IMAGE_ASSET_NOT_FOUND,
    YAN_IMAGE_ASSET_IMAGE_INDEX, YAN_IMAGE_ASSET_IMAGE_LIMIT, YAN_IMAGE_ASSET_DIRECTORY_FULL, YAN_IMAGE_ASSET_NOSPACE,
    YAN_IMAGE_ASSET_ASSET_MISSING, YAN_IMAGE_ASSET_ASSET_CORRUPT, YAN_IMAGE_ASSET_DEPENDENCY, YAN_IMAGE_ASSET_CORRUPT,
    YAN_IMAGE_ASSET_UNSUPPORTED, YAN_IMAGE_ASSET_IO
} YanImageAssetResult;
typedef struct { char name[32]; uint32_t bytes; char sha256[65]; const char *mime_type; } YanImageAssetItem;
typedef struct {
    uint8_t source_sha256[32]; uint32_t total, offset, shown, next_offset; bool complete;
    YanImageAssetItem images[YAN_IMAGE_LIST_PAGE_MAX];
} YanImageAssetList;
typedef struct {
    uint8_t source_sha256[32]; char name[32]; uint32_t bytes; char sha256[65]; const char *mime_type; uint8_t *data;
} YanImageAssetRead;
typedef struct {
    const char *image, *import_dir, *source_name, *name;
    bool dry_run, has_expected_source; uint8_t expected_source[32];
} YanImageImportOptions;
typedef struct {
    bool dry_run, unchanged, repaired_asset, committed, index_existed, has_previous_source;
    char name[32]; uint32_t bytes, old_index_len, new_index_len; char sha256[65]; const char *mime_type;
    uint8_t source_sha256[32], previous_source_sha256[32], *old_index, *new_index;
} YanImageImportResult;
const char *yan_image_asset_result_name(YanImageAssetResult result);
void yan_image_assets_read_free(YanImageAssetRead *out);
void yan_image_assets_import_free(YanImageImportResult *out);
YanImageAssetResult yan_image_assets_list(const char *image, uint32_t offset, const uint8_t *expected_source, const volatile sig_atomic_t *cancel, YanImageAssetList *out);
YanImageAssetResult yan_image_assets_read(const char *image, const char *name, const uint8_t *expected_source, const volatile sig_atomic_t *cancel, YanImageAssetRead *out);
YanImageAssetResult yan_image_assets_import(const YanImageImportOptions *options, YanImageImportResult *out);
#endif
