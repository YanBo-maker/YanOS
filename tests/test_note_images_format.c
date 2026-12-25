#include "note_images_format.h"
#include "unity.h"
#include <stdio.h>
#include <string.h>

static const char HASH_A[65] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const char HASH_B[65] =
    "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210";
static uint8_t big_blob[YAN_IMAGE_MAX_BYTES + 1u];

typedef struct {
    YanImageRef items[32];
    uint32_t count;
    uint32_t stop_at;
} RefLog;

typedef struct {
    YanImageEntry last;
    uint32_t count;
    uint32_t stop_at;
} IndexLog;

typedef struct {
    YanBlockReference last;
    uint32_t count;
} BlockRefLog;

static bool collect_bref(void *ctx, const YanBlockReference *r)
{
    BlockRefLog *log = ctx;
    log->last = *r;
    ++log->count;
    return true;
}

static bool collect_ref(void *ctx, const YanImageRef *r)
{
    RefLog *log = ctx;
    if (log->stop_at != 0u && log->count + 1u == log->stop_at) return false;
    if (log->count < 32u) log->items[log->count] = *r;
    ++log->count;
    return true;
}

static bool collect_idx(void *ctx, const YanImageEntry *e)
{
    IndexLog *log = ctx;
    if (log->stop_at != 0u && log->count + 1u == log->stop_at) return false;
    log->last = *e;
    ++log->count;
    return true;
}

static YanImageResult scan_refs(const char *text, uint32_t offset, uint32_t line,
                                uint32_t chunk, RefLog *log)
{
    YanImageRefParser p;
    memset(&p, 0, sizeof p);
    uint32_t len = (uint32_t)strlen(text);
    YanImageResult r = yan_image_ref_init(&p, offset, line, collect_ref, log);
    for (uint32_t pos = 0u; r == YAN_IMAGE_OK && pos < len; pos += chunk) {
        uint32_t take = len - pos < chunk ? len - pos : chunk;
        r = yan_image_ref_feed(&p, (const uint8_t *)text + pos, take);
    }
    if (r == YAN_IMAGE_OK) r = yan_image_ref_finish(&p);
    return r;
}

static YanImageResult parse_idx(const char *text, uint32_t chunk, IndexLog *log)
{
    YanImageIndexParser p;
    memset(&p, 0, sizeof p);
    uint32_t len = (uint32_t)strlen(text);
    YanImageResult r = yan_image_index_init(&p, collect_idx, log);
    for (uint32_t pos = 0u; r == YAN_IMAGE_OK && pos < len; pos += chunk) {
        uint32_t take = len - pos < chunk ? len - pos : chunk;
        r = yan_image_index_feed(&p, (const uint8_t *)text + pos, take);
    }
    if (r == YAN_IMAGE_OK) r = yan_image_index_finish(&p);
    return r;
}

void setUp(void) { }
void tearDown(void) { }

static void format_names_magic_and_sizes(void)
{
    static const uint8_t png[8] = {0x89u, 0x50u, 0x4eu, 0x47u, 0x0du, 0x0au, 0x1au, 0x0au};
    static const uint8_t jpg[3] = {0xffu, 0xd8u, 0xffu};
    static const uint8_t webp[12] = {'R', 'I', 'F', 'F', 0u, 0u, 0u, 0u, 'W', 'E', 'B', 'P'};
    static const uint8_t gif87[6] = {'G', 'I', 'F', '8', '7', 'a'};
    static const uint8_t gif89[6] = {'G', 'I', 'F', '8', '9', 'a'};
    YanImageKind kind = YAN_IMAGE_NONE;

    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_PNG, yan_image_name_kind((const uint8_t *)"a.png", 5u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_JPEG, yan_image_name_kind((const uint8_t *)"a.jpg", 5u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_JPEG, yan_image_name_kind((const uint8_t *)"a.jpeg", 6u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_WEBP, yan_image_name_kind((const uint8_t *)"a.webp", 6u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_GIF, yan_image_name_kind((const uint8_t *)"a.gif", 5u));
    TEST_ASSERT_EQUAL_STRING("image/png", yan_image_mime_type(YAN_IMAGE_PNG));
    TEST_ASSERT_EQUAL_STRING("image/jpeg", yan_image_mime_type(YAN_IMAGE_JPEG));
    TEST_ASSERT_EQUAL_STRING("image/webp", yan_image_mime_type(YAN_IMAGE_WEBP));
    TEST_ASSERT_EQUAL_STRING("image/gif", yan_image_mime_type(YAN_IMAGE_GIF));
    TEST_ASSERT_NULL(yan_image_mime_type(YAN_IMAGE_NONE));

    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_IMAGE_NONE,
        yan_image_name_kind((const uint8_t *)"img.index", 9u), "img_index_reserved");
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_NONE, yan_image_name_kind((const uint8_t *)"a.PNG", 5u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_NONE, yan_image_name_kind((const uint8_t *)"a.svg", 5u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_NONE, yan_image_name_kind((const uint8_t *)".png", 4u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_NONE, yan_image_name_kind((const uint8_t *)"a/b.png", 7u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_NONE,
        yan_image_name_kind((const uint8_t *)"aaaaaaaaaaaaaaaaaaaaaaaaaaaa.png", 32u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_PNG,
        yan_image_name_kind((const uint8_t *)"aaaaaaaaaaaaaaaaaaaaaaaaaaa.png", 31u));

    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK,
        yan_image_validate_blob((const uint8_t *)"a.png", 5u, png, sizeof png, &kind));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_PNG, kind);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK,
        yan_image_validate_blob((const uint8_t *)"a.jpg", 5u, jpg, sizeof jpg, &kind));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK,
        yan_image_validate_blob((const uint8_t *)"a.jpeg", 6u, jpg, sizeof jpg, &kind));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK,
        yan_image_validate_blob((const uint8_t *)"a.webp", 6u, webp, sizeof webp, &kind));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK,
        yan_image_validate_blob((const uint8_t *)"a.gif", 5u, gif87, sizeof gif87, &kind));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK,
        yan_image_validate_blob((const uint8_t *)"a.gif", 5u, gif89, sizeof gif89, &kind));

    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_IMAGE_INVALID_IMAGE,
        yan_image_validate_blob((const uint8_t *)"a.png", 5u, jpg, sizeof jpg, NULL),
        "magic_mismatch_rejected");
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID_IMAGE,
        yan_image_validate_blob((const uint8_t *)"a.png", 5u, png, 7u, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID_IMAGE,
        yan_image_validate_blob((const uint8_t *)"a.webp", 6u, webp, 11u, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID_IMAGE,
        yan_image_validate_blob((const uint8_t *)"a.webp", 6u,
                                (const uint8_t *)"RIFF\0\0\0\0WAVE", 12u, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID_IMAGE,
        yan_image_validate_blob((const uint8_t *)"a.gif", 5u,
                                (const uint8_t *)"GIF90a", 6u, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID_IMAGE,
        yan_image_validate_blob((const uint8_t *)"a.png", 5u, NULL, 0u, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID,
        yan_image_validate_blob((const uint8_t *)"a.svg", 5u, NULL, 0u, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID,
        yan_image_validate_blob((const uint8_t *)"a.png", 5u, NULL, 8u, NULL));

    memset(big_blob, 0, sizeof big_blob);
    memcpy(big_blob, png, sizeof png);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK,
        yan_image_validate_blob((const uint8_t *)"max.png", 7u, big_blob, YAN_IMAGE_MAX_BYTES, NULL));
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_IMAGE_TOO_LARGE,
        yan_image_validate_blob((const uint8_t *)"max.png", 7u, big_blob,
                                YAN_IMAGE_MAX_BYTES + 1u, NULL),
        "blob_too_large_rejected");
    big_blob[0] = 'X';
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_TOO_LARGE,
        yan_image_validate_blob((const uint8_t *)"max.png", 7u, big_blob,
                                YAN_IMAGE_MAX_BYTES + 1u, NULL));
}

static void format_index_rules_and_limits(void)
{
    IndexLog log;
    char line[256];
    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, parse_idx("", 1u, &log));
    TEST_ASSERT_EQUAL_UINT32(0u, log.count);

    snprintf(line, sizeof line, "a.png 1 %s\nb.webp 1048576 %s\n", HASH_A, HASH_B);
    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, parse_idx(line, 1u, &log));
    TEST_ASSERT_EQUAL_UINT32(2u, log.count);
    TEST_ASSERT_EQUAL_STRING("b.webp", log.last.name);
    TEST_ASSERT_EQUAL_UINT32(1048576u, log.last.bytes);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_WEBP, log.last.kind);
    TEST_ASSERT_EQUAL_STRING(HASH_B, log.last.sha256);

    /* Duplicate and out-of-order rejected. */
    snprintf(line, sizeof line, "a.png 1 %s\na.png 2 %s\n", HASH_A, HASH_B);
    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_IMAGE_INDEX, parse_idx(line, 7u, &log),
        "index_duplicate_rejected");
    snprintf(line, sizeof line, "b.png 1 %s\na.png 2 %s\n", HASH_A, HASH_B);
    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_IMAGE_INDEX, parse_idx(line, 7u, &log),
        "index_order_rejected");

    /* Malformed lines: CRLF, leading zero, 0, >1MiB, missing final LF,
     * uppercase hex, trailing space, bad ext, @yan-note, double space, NUL. */
    const char *bad_fmt[] = {
        "a.png 1 %s\r\n",
        "a.png 01 %s\n",
        "a.png 0 %s\n",
        "a.png 1048577 %s\n",
        "a.png 1 %s",
        "a.png 1 %s \n",
        "a.png  1 %s\n",
        "a.svg 1 %s\n",
        "img.index 1 %s\n",
        "@yan-note 1\n@end\n",
        "a.png 1 A123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n",
        "a.png 1 0123456789abcdef\n",
        "\n",
    };
    for (uint32_t i = 0u; i < sizeof bad_fmt / sizeof bad_fmt[0]; ++i) {
        snprintf(line, sizeof line, bad_fmt[i], HASH_A);
        memset(&log, 0, sizeof log);
        TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INDEX, parse_idx(line, 5u, &log));
    }
    const uint8_t nul_idx[] = "a.png\0 1 \n";
    YanImageIndexParser p;
    memset(&p, 0, sizeof p);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, yan_image_index_init(&p, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, yan_image_index_feed(&p, NULL, 0u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INDEX, yan_image_index_feed(&p, nul_idx, sizeof nul_idx - 1u));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INDEX, yan_image_index_finish(&p));

    /* Exactly 1024 valid sorted entries pass; 1025th valid sorted -> IMAGE_LIMIT,
     * whereas 1025th duplicate or malformed -> IMAGE_INDEX. */
    memset(&p, 0, sizeof p);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, yan_image_index_init(&p, NULL, NULL));
    for (uint32_t i = 0u; i < YAN_IMAGE_INDEX_MAX; ++i) {
        int len = snprintf(line, sizeof line, "i%04u.png %u %s\n", i, i + 1u, HASH_A);
        TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, yan_image_index_feed(&p, (const uint8_t *)line, (uint32_t)len));
    }
    YanImageIndexParser dup_p = p, bad_p = p;
    int len = snprintf(line, sizeof line, "i1024.png 1 %s\n", HASH_A);
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_IMAGE_LIMIT,
        yan_image_index_feed(&p, (const uint8_t *)line, (uint32_t)len), "index_1025_limit");
    len = snprintf(line, sizeof line, "i1023.png 1 %s\n", HASH_A);
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_IMAGE_INDEX,
        yan_image_index_feed(&dup_p, (const uint8_t *)line, (uint32_t)len),
        "index_1025_dup_is_index");
    len = snprintf(line, sizeof line, "i1024.png 0 %s\n", HASH_A);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INDEX,
        yan_image_index_feed(&bad_p, (const uint8_t *)line, (uint32_t)len));

    /* Callback stop is sticky. */
    snprintf(line, sizeof line, "a.png 1 %s\nb.png 1 %s\n", HASH_A, HASH_B);
    memset(&log, 0, sizeof log);
    log.stop_at = 1u;
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_STOPPED, parse_idx(line, 100u, &log));
}

static void format_refs_bang_rollback_and_block_coexistence(void)
{
    RefLog log;
    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, scan_refs("!![[a.png]]", 0u, 1u, 1u, &log));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, log.count, "ref_double_bang_count");
    TEST_ASSERT_EQUAL_STRING("a.png", log.items[0].target);
    TEST_ASSERT_EQUAL_UINT32(1u, log.items[0].start);
    TEST_ASSERT_EQUAL_UINT32(11u, log.items[0].end);

    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, scan_refs("![![[a.png]]", 0u, 1u, 2u, &log));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, log.count, "ref_open2_bang_count");
    TEST_ASSERT_EQUAL_UINT32(2u, log.items[0].start);
    TEST_ASSERT_EQUAL_UINT32(12u, log.items[0].end);

    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, scan_refs("![[a.png![[b.png]]", 0u, 1u, 3u, &log));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, log.count, "ref_name_bang_count");
    TEST_ASSERT_EQUAL_STRING("b.png", log.items[0].target);
    TEST_ASSERT_EQUAL_UINT32(8u, log.items[0].start);
    TEST_ASSERT_EQUAL_UINT32(18u, log.items[0].end);

    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, scan_refs("![[a.png]![[b.png]]", 0u, 1u, 1u, &log));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, log.count, "ref_close_bang_count");
    TEST_ASSERT_EQUAL_STRING("b.png", log.items[0].target);
    TEST_ASSERT_EQUAL_UINT32(9u, log.items[0].start);
    TEST_ASSERT_EQUAL_UINT32(19u, log.items[0].end);

    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK,
        scan_refs("![[1234567890123456789012345678901![[b.png]]", 0u, 1u, 4u, &log));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, log.count, "ref_31_overflow_bang");
    TEST_ASSERT_EQUAL_STRING("b.png", log.items[0].target);
    TEST_ASSERT_EQUAL_UINT32(34u, log.items[0].start);
    TEST_ASSERT_EQUAL_UINT32(44u, log.items[0].end);

    /* Mixed with [[note.txt#blk]], ![[note.txt#blk]], ![[img.index]], @kg, arbitrary ext. */
    const char *mix =
        "[[note.txt#blk]] ![[note.txt#blk]] ![[img.index]] ![[.]] ![[..]]\n"
        "@kg fact\n![[raw.txt]]![[pic.png]]\n![[a.png\n]]\n";
    memset(&log, 0, sizeof log);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, scan_refs(mix, 20u, 4u, 5u, &log));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(2u, log.count, "ref_img_index_reserved");
    TEST_ASSERT_EQUAL_STRING("raw.txt", log.items[0].target);
    TEST_ASSERT_EQUAL_UINT32(6u, log.items[0].line);
    TEST_ASSERT_EQUAL_STRING("pic.png", log.items[1].target);
    TEST_ASSERT_EQUAL_UINT32(6u, log.items[1].line);
    TEST_ASSERT_EQUAL_UINT32(log.items[0].end, log.items[1].start);

    /* Verify YanBlockParser still sees [[note.txt#blk]] inside ![[note.txt#blk]]. */
    YanBlockParser bp;
    BlockRefLog blog;
    memset(&bp, 0, sizeof bp);
    memset(&blog, 0, sizeof blog);
    TEST_ASSERT_EQUAL_INT(YAN_BLOCK_OK, yan_block_parser_init(&bp, 0u, 1u, collect_bref, &blog));
    TEST_ASSERT_EQUAL_INT(YAN_BLOCK_OK, yan_block_parser_feed(&bp,
        (const uint8_t *)"![[note.txt#blk]]", 17u));
    TEST_ASSERT_EQUAL_INT(YAN_BLOCK_OK, yan_block_parser_finish(&bp));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, blog.count, "block_ref_coexists");
    TEST_ASSERT_EQUAL_STRING("note.txt", blog.last.target.name);
    TEST_ASSERT_EQUAL_STRING("blk", blog.last.target.id);
    TEST_ASSERT_EQUAL_UINT32(1u, blog.last.start);
    TEST_ASSERT_EQUAL_UINT32(17u, blog.last.end);

    /* Callback stop & post-finish INVALID. */
    memset(&log, 0, sizeof log);
    log.stop_at = 1u;
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_STOPPED, scan_refs("![[a.png]]![[b.png]]", 0u, 1u, 32u, &log));
    YanImageRefParser rp;
    memset(&rp, 0, sizeof rp);
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_image_ref_init(&rp, 0u, 0u, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, yan_image_ref_init(&rp, 0u, 1u, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, yan_image_ref_finish(&rp));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_image_ref_feed(&rp, NULL, 0u));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(format_names_magic_and_sizes);
    RUN_TEST(format_index_rules_and_limits);
    RUN_TEST(format_refs_bang_rollback_and_block_coexistence);
    return UNITY_END();
}
