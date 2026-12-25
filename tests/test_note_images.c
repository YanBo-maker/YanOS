#include "shell.h"
#include "fs_test_support.h"
#include "search_linear.h"
#include "search_terms_linear.h"
#include "unity.h"
#include <stdio.h>
#include <string.h>

static const char HASH_A[65] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const char HASH_B[65] = "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210";
static uint8_t disk[128][4096], output[65536];
static char large_buf[120000];
static YanFs fs, other_fs;
static YanImageContext images, other_images;
static YanBlockContext blocks;
static YanNoteContext notes;
static YanRelationContext relations;
static YanSearchLinear linear;
static YanSearch search;
static YanSearchTermsLinear term_linear;
static YanSearchTerms terms;
static YanShell shell;
static uint32_t reads, writes, out_len, fail_at, read_fail;
static bool reenter;
static YanShellResult nested_exec, nested_bind;
static YanImageResult nested_query;

static YanFsIoResult capacity(void *p, uint64_t *n) { (void)p; *n = 128u; return YAN_FS_IO_OK; }
static YanFsIoResult read_blk(void *p, uint32_t lba, uint8_t *out)
{
    (void)p; ++reads;
    if (lba >= 128u || (read_fail != 0u && reads == read_fail)) return YAN_FS_IO_ERROR;
    memcpy(out, disk[lba], 4096u); return YAN_FS_IO_OK;
}
static YanFsIoResult write_blk(void *p, uint32_t lba, const uint8_t *in)
{ (void)p; ++writes; if (lba >= 128u) return YAN_FS_IO_ERROR; memcpy(disk[lba], in, 4096u); return YAN_FS_IO_OK; }

static bool putc_sink(void *p, uint8_t b)
{
    (void)p;
    if (reenter) {
        reenter = false;
        nested_exec = yan_shell_execute(&shell, (const uint8_t *)"ls", 2u);
        nested_bind = yan_shell_bind_images(&shell, NULL);
    }
    if (fail_at != 0u && out_len + 1u == fail_at) return false;
    if (out_len + 1u >= sizeof output) return false;
    output[out_len++] = b; output[out_len] = 0u; return true;
}

static bool row_noop(void *ctx, const YanImageRow *r)
{
    (void)r;
    if (ctx != NULL && *(bool *)ctx) {
        nested_query = yan_images_query(&images, "n", row_noop, NULL, NULL);
        return false;
    }
    return true;
}

static void put_file(const char *name, const char *text)
{ TEST_ASSERT_EQUAL_INT(YAN_FS_OK, yan_fs_create(&fs, name, (const uint8_t *)text, (uint32_t)strlen(text))); }

static YanShellResult run_cmd(const char *cmd)
{
    out_len = 0u; output[0] = 0u;
    return yan_shell_execute(&shell, (const uint8_t *)cmd, (uint32_t)strlen(cmd));
}

void setUp(void)
{
    memset(disk, 0, sizeof disk); memset(&fs, 0, sizeof fs); memset(&other_fs, 0, sizeof other_fs);
    memset(&images, 0, sizeof images); memset(&other_images, 0, sizeof other_images);
    memset(&blocks, 0, sizeof blocks); memset(&notes, 0, sizeof notes); memset(&relations, 0, sizeof relations);
    memset(&shell, 0, sizeof shell); memset(&search, 0, sizeof search); memset(&terms, 0, sizeof terms);
    memset(&linear, 0, sizeof linear); memset(&term_linear, 0, sizeof term_linear);
    reads = writes = out_len = fail_at = read_fail = 0u; reenter = false;
    YanFsBlockIo io = {NULL, capacity, read_blk, write_blk};
    YanShellOutput sink = {NULL, putc_sink};
    TEST_ASSERT_EQUAL_INT(YAN_FS_OK, yan_fs_format_metadata(disk[0], 128u));
    TEST_ASSERT_EQUAL_INT(YAN_FS_OK, test_fs_init(&fs, io));
    TEST_ASSERT_EQUAL_INT(YAN_FS_OK, yan_fs_mount(&fs));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_OK, yan_images_init(&images, &fs));
    TEST_ASSERT_EQUAL_INT(YAN_BLOCK_OK, test_blocks_init(&blocks, &fs));
    TEST_ASSERT_EQUAL_INT(YAN_NOTE_OK, test_note_init(&notes, &fs));
    TEST_ASSERT_EQUAL_INT(YAN_NOTE_OK, test_relation_init(&relations, &fs));
    TEST_ASSERT_EQUAL_INT(YAN_SEARCH_OK, yan_search_linear_init(&linear, &fs));
    TEST_ASSERT_EQUAL_INT(YAN_SEARCH_OK, yan_search_init(&search, yan_search_linear_backend(&linear)));
    TEST_ASSERT_EQUAL_INT(YAN_SEARCH_TERMS_OK, test_terms_linear_init(&term_linear, &fs));
    TEST_ASSERT_EQUAL_INT(YAN_SEARCH_TERMS_OK, yan_search_terms_init(&terms, yan_search_terms_linear_backend(&term_linear)));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_init(&shell, &fs, &search, &terms, sink));
}
void tearDown(void) { }

static void service_guards_and_reentry(void)
{
    YanImageSummary sum = {99u, 77u};
    YanImageSummary orig = sum;
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_images_init(NULL, &fs));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_images_init(&other_images, &other_fs));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_images_init((YanImageContext *)&fs, &fs));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_images_query(&other_images, "n", row_noop, NULL, &sum));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_images_query(&images, "n", NULL, NULL, &sum));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_images_query(&images, "..", row_noop, NULL, &sum));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_images_query(&images, "n", row_noop, NULL, (YanImageSummary *)&images));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_INVALID, yan_images_query(&images, (const char *)&images, row_noop, NULL, &sum));
    TEST_ASSERT_EQUAL_MEMORY(&orig, &sum, sizeof sum);

    put_file("n", "![[a.png]]\n");
    uint32_t w0 = writes;
    bool stop = true;
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_STOPPED, yan_images_query(&images, "n", row_noop, &stop, &sum));
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_BUSY, nested_query);
    TEST_ASSERT_EQUAL_MEMORY(&orig, &sum, sizeof sum);
    TEST_ASSERT_EQUAL_UINT32(w0, writes);
}

static void service_corrupt_and_limit_index_even_when_zero_refs(void)
{
    put_file("empty", "plain text with no image refs\n");
    put_file("img.index", "bad line\n");
    YanImageSummary sum = {42u, 42u};
    YanImageSummary orig = sum;
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_IMAGE_INDEX,
        yan_images_query(&images, "empty", row_noop, NULL, &sum), "zero_refs_bad_index");
    TEST_ASSERT_EQUAL_MEMORY(&orig, &sum, sizeof sum);

    uint32_t pos = 0u;
    for (uint32_t i = 0u; i <= YAN_IMAGE_INDEX_MAX; ++i)
        pos += (uint32_t)snprintf(large_buf + pos, sizeof large_buf - pos, "i%04u.png %u %s\n", i, i + 1u, HASH_A);
    TEST_ASSERT_EQUAL_INT(YAN_FS_OK, yan_fs_replace(&fs, "img.index", (const uint8_t *)large_buf, pos));
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_IMAGE_LIMIT,
        yan_images_query(&images, "empty", row_noop, NULL, &sum), "zero_refs_limit_index");
    TEST_ASSERT_EQUAL_MEMORY(&orig, &sum, sizeof sum);

    /* IO error during read propagates. */
    uint32_t w0 = writes;
    read_fail = reads + 1u;
    TEST_ASSERT_EQUAL_INT(YAN_IMAGE_IO, yan_images_query(&images, "empty", row_noop, NULL, &sum));
    TEST_ASSERT_EQUAL_UINT32(w0, writes);
}

static void shell_unbound_binding_overlap_and_help(void)
{
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images n"));
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ERROR UNKNOWN_COMMAND\r\n", (const char *)output, "images_unbound_unknown");
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("help"));
    TEST_ASSERT_NULL(strstr((const char *)output, "images NAME:"));

    TEST_ASSERT_EQUAL_INT(YAN_SHELL_INVALID, yan_shell_bind_images(&shell, &other_images));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_INVALID, yan_shell_bind_images(&shell, (YanImageContext *)&shell));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_bind_metadata(&shell, &notes));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_bind_relations(&shell, &relations));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_bind_blocks(&shell, &blocks));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_INVALID, yan_shell_bind_images(&shell, (YanImageContext *)&blocks));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_INVALID, yan_shell_bind_images(&shell, (YanImageContext *)&notes));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_INVALID, yan_shell_bind_images(&shell, (YanImageContext *)&relations));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_bind_images(&shell, &images));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_INVALID, yan_shell_bind_blocks(&shell, (YanBlockContext *)&images));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_INVALID, yan_shell_bind_metadata(&shell, (YanNoteContext *)&images));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_INVALID, yan_shell_bind_relations(&shell, (YanRelationContext *)&images));
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_SHELL_INVALID,
        yan_shell_execute(&shell, (const uint8_t *)&images, 4u), "images_line_alias_rejected");

    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("help"));
    const char *blk_pos = strstr((const char *)output, "block backlinks NAME#ID:");
    const char *img_pos = strstr((const char *)output, "images NAME: list a note's referenced images and registry state\r\n");
    TEST_ASSERT_NOT_NULL(blk_pos);
    TEST_ASSERT_NOT_NULL(img_pos);
    TEST_ASSERT_TRUE(img_pos > blk_pos);

    /* USAGE errors perform zero FS reads. */
    uint32_t before = reads;
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images"));
    TEST_ASSERT_EQUAL_STRING("ERROR USAGE\r\n", (const char *)output);
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images a b"));
    TEST_ASSERT_EQUAL_STRING("ERROR USAGE\r\n", (const char *)output);
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images .."));
    TEST_ASSERT_EQUAL_STRING("ERROR USAGE\r\n", (const char *)output);
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images a/b"));
    TEST_ASSERT_EQUAL_STRING("ERROR USAGE\r\n", (const char *)output);
    TEST_ASSERT_EQUAL_UINT32(before, reads);
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_bind_images(&shell, NULL));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images n"));
    TEST_ASSERT_EQUAL_STRING("ERROR UNKNOWN_COMMAND\r\n", (const char *)output);
}

static void shell_golden_links_invariance_and_top20(void)
{
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_bind_relations(&shell, &relations));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_bind_blocks(&shell, &blocks));
    put_file("s", "target");
    put_file("n", "@yan-note 1\ntitle: ![[hdr.png]]\nlink: s\n@end\n![[a.png]]\n@block b1\r\n![[missing.png]] ![[a.png]]\n@block b2\n");
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("links n"));
    char links_before[256];
    size_t copy_len = out_len < sizeof links_before - 1u ? out_len : sizeof links_before - 1u;
    memcpy(links_before, output, copy_len);
    links_before[copy_len] = '\0';

    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_bind_images(&shell, &images));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("links n"));
    TEST_ASSERT_EQUAL_STRING(links_before, (const char *)output);

    /* Without img.index: all DANGLING. */
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images n"));
    TEST_ASSERT_EQUAL_STRING_MESSAGE(
        "IMAGE source=n block=NONE line=5 bytes=45:55 target=a.png state=DANGLING\r\n"
        "IMAGE source=n block=#b1 line=7 bytes=67:83 target=missing.png state=DANGLING\r\n"
        "IMAGE source=n block=#b1 line=7 bytes=84:94 target=a.png state=DANGLING\r\n"
        "OK images total=3 shown=3\r\n", (const char *)output, "images_dangling_golden");

    /* With valid img.index: both occurrences of a.png report OK with size and sha256. */
    char idx[256];
    snprintf(idx, sizeof idx, "a.png 123 %s\n", HASH_B);
    put_file("img.index", idx);
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images n"));
    char expect[1024];
    snprintf(expect, sizeof expect,
        "IMAGE source=n block=NONE line=5 bytes=45:55 target=a.png state=OK size=123 sha256=%s\r\n"
        "IMAGE source=n block=#b1 line=7 bytes=67:83 target=missing.png state=DANGLING\r\n"
        "IMAGE source=n block=#b1 line=7 bytes=84:94 target=a.png state=OK size=123 sha256=%s\r\n"
        "OK images total=3 shown=3\r\n", HASH_B, HASH_B);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(expect, (const char *)output, "images_registered_golden");

    /* >20 refs truncated to 20, total remains 25. */
    uint32_t pos = 0u;
    for (uint32_t i = 0u; i < 25u; ++i) pos += (uint32_t)snprintf(large_buf + pos, sizeof large_buf - pos, "![[a.png]]");
    put_file("many", large_buf);
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images many"));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr((const char *)output, "OK images total=25 shown=20\r\n"), "images_top20_total");

    /* Zero refs OK receipt. */
    put_file("zero", "no images here");
    uint32_t w0 = writes;
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images zero"));
    TEST_ASSERT_EQUAL_STRING("OK images total=0 shown=0\r\n", (const char *)output);
    TEST_ASSERT_EQUAL_UINT32(w0, writes);
}

static void shell_error_priorities_and_output_fatal(void)
{
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, yan_shell_bind_images(&shell, &images));
    put_file("img.index", "CORRUPT\n");
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images absent"));
    TEST_ASSERT_EQUAL_STRING("ERROR NOT_FOUND\r\n", (const char *)output);

    /* Late binary beats metadata, block format and img.index. */
    uint8_t bin[9000]; memset(bin, 'x', sizeof bin);
    memcpy(bin, "@yan-note 9\n@block\n![[a.png]]\n", 30u); bin[8500] = 0u;
    TEST_ASSERT_EQUAL_INT(YAN_FS_OK, yan_fs_create(&fs, "bin", bin, sizeof bin));
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images bin"));
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ERROR INVALID_TEXT\r\n", (const char *)output, "images_text_priority");

    /* METADATA beats BLOCK_FORMAT and IMAGE_INDEX. */
    put_file("badmeta", "@yan-note 9\n@block\n");
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images badmeta"));
    TEST_ASSERT_EQUAL_STRING("ERROR METADATA\r\n", (const char *)output);

    /* BLOCK_FORMAT / AMBIGUOUS / LIMIT beat IMAGE_INDEX; @block ![[a.png]] yields zero rows. */
    put_file("badblk", "@block ![[a.png]]\n");
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images badblk"));
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ERROR BLOCK_FORMAT\r\n", (const char *)output, "images_block_priority");
    put_file("dup", "@block a\n@block a\n");
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images dup"));
    TEST_ASSERT_EQUAL_STRING("ERROR AMBIGUOUS\r\n", (const char *)output);
    uint32_t pos = 0u;
    for (uint32_t i = 0u; i < 65u; ++i) pos += (uint32_t)snprintf(large_buf + pos, sizeof large_buf - pos, "@block b%02u\n", i);
    put_file("lim", large_buf);
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images lim"));
    TEST_ASSERT_EQUAL_STRING("ERROR LIMIT\r\n", (const char *)output);

    /* Valid note with corrupt img.index -> IMAGE_INDEX (non-fatal, zero IMAGE rows). */
    put_file("ok", "![[a.png]]\n");
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_OK, run_cmd("images ok"));
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ERROR IMAGE_INDEX\r\n", (const char *)output, "images_index_error_nonfatal");

    /* Mid-row putc failure returns FATAL and blocks reentry. */
    TEST_ASSERT_EQUAL_INT(YAN_FS_OK, yan_fs_remove(&fs, "img.index"));
    uint32_t w0 = writes;
    fail_at = 10u; reenter = true;
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_SHELL_FATAL, run_cmd("images ok"), "images_output_fatal");
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_BUSY, nested_exec);
    TEST_ASSERT_EQUAL_INT(YAN_SHELL_BUSY, nested_bind);
    TEST_ASSERT_EQUAL_UINT32(w0, writes);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(service_guards_and_reentry);
    RUN_TEST(service_corrupt_and_limit_index_even_when_zero_refs);
    RUN_TEST(shell_unbound_binding_overlap_and_help);
    RUN_TEST(shell_golden_links_invariance_and_top20);
    RUN_TEST(shell_error_priorities_and_output_fatal);
    return UNITY_END();
}
