#define _XOPEN_SOURCE 700
#include "mcp_term_search.h"
#include "search_terms.h"
#include "semantic_sha256.h"
#include "unity.h"
#include "yanfs.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <yyjson.h>

extern YanSearchTermsResult __real_yan_search_terms(
    YanSearchTerms *, const uint8_t *, uint32_t, YanSearchTermsSink, YanSearchTermsSummary *);
static const char *hook_flip_path;
static volatile sig_atomic_t *hook_cancel_flag;
YanSearchTermsResult __wrap_yan_search_terms(
    YanSearchTerms *t, const uint8_t *q, uint32_t ql, YanSearchTermsSink sink, YanSearchTermsSummary *sum)
{
    YanSearchTermsResult r = __real_yan_search_terms(t, q, ql, sink, sum);
    if (hook_flip_path) {
        int fd = open(hook_flip_path, O_RDWR);
        if (fd >= 0) {
            uint8_t b = 0;
            if (pread(fd, &b, 1, 4096) == 1) {
                b ^= 1u;
                ssize_t w = pwrite(fd, &b, 1, 4096);
                (void)w;
            }
            close(fd);
        }
        hook_flip_path = NULL;
    }
    if (hook_cancel_flag) {
        *hook_cancel_flag = 1;
        hook_cancel_flag = NULL;
    }
    return r;
}

static char tmp_dir[128];
void setUp(void) { hook_flip_path = NULL; hook_cancel_flag = NULL; }
void tearDown(void) {}

typedef struct {
    const char *name;
    const uint8_t *data;
    uint32_t len;
    uint32_t slot;
} FixtureFile;

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void write_image(const char *path, uint32_t version, uint32_t capacity,
                        const FixtureFile *files, size_t count)
{
    uint32_t dir_blocks = (capacity + 1u) / 64u;
    uint32_t data_blocks = 0u;
    for (size_t i = 0; i < count; ++i)
        data_blocks += files[i].len ? (files[i].len + 4095u) / 4096u : 0u;
    uint32_t total_blocks = dir_blocks + (data_blocks ? data_blocks : 1u);
    size_t img_size = (size_t)total_blocks * 4096u;
    uint8_t *raw = calloc(1, img_size);
    TEST_ASSERT_NOT_NULL(raw);
    TEST_ASSERT_EQUAL_INT(YAN_FS_OK, yan_fs_format_directory(raw, dir_blocks, total_blocks));
    if (version != 1u && version != 2u) put_u32(raw + 8, version);
    uint32_t lba = dir_blocks;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *ent = raw + 64u + (size_t)files[i].slot * 64u;
        size_t nlen = strlen(files[i].name);
        memcpy(ent, files[i].name, nlen);
        uint32_t cnt = files[i].len ? (files[i].len + 4095u) / 4096u : 0u;
        put_u32(ent + 32, files[i].len);
        put_u32(ent + 36, cnt ? lba : 0u);
        put_u32(ent + 40, cnt);
        if (files[i].len) memcpy(raw + (size_t)lba * 4096u, files[i].data, files[i].len);
        lba += cnt;
    }
    put_u32(raw + 60, yan_fs_directory_crc(raw, dir_blocks));
    int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0600);
    TEST_ASSERT_TRUE(fd >= 0);
    size_t off = 0;
    while (off < img_size) {
        ssize_t w = write(fd, raw + off, img_size - off);
        TEST_ASSERT_TRUE(w > 0);
        off += (size_t)w;
    }
    TEST_ASSERT_EQUAL_INT(0, close(fd));
    free(raw);
}
static void expected_sha(const FixtureFile *files, size_t count, uint8_t out[32])
{
    size_t order[32];
    TEST_ASSERT_TRUE(count <= 32);
    for (size_t i = 0; i < count; ++i) order[i] = i;
    for (size_t i = 0; i < count; ++i)
        for (size_t j = i + 1; j < count; ++j)
            if (strcmp(files[order[i]].name, files[order[j]].name) > 0) {
                size_t t = order[i]; order[i] = order[j]; order[j] = t;
            }
    YanSemanticSha256 h = {0};
    TEST_ASSERT_EQUAL_INT(YAN_SEMANTIC_OK, yan_semantic_sha256_init(&h));
    for (size_t i = 0; i < count; ++i) {
        const FixtureFile *f = &files[order[i]];
        uint8_t buf[4];
        put_u32(buf, f->slot); TEST_ASSERT_EQUAL_INT(YAN_SEMANTIC_OK, yan_semantic_sha256_update(&h, buf, 4));
        uint32_t nl = (uint32_t)strlen(f->name);
        put_u32(buf, nl); TEST_ASSERT_EQUAL_INT(YAN_SEMANTIC_OK, yan_semantic_sha256_update(&h, buf, 4));
        TEST_ASSERT_EQUAL_INT(YAN_SEMANTIC_OK, yan_semantic_sha256_update(&h, (const uint8_t *)f->name, nl));
        put_u32(buf, f->len); TEST_ASSERT_EQUAL_INT(YAN_SEMANTIC_OK, yan_semantic_sha256_update(&h, buf, 4));
        TEST_ASSERT_EQUAL_INT(YAN_SEMANTIC_OK, yan_semantic_sha256_update(&h, f->data, f->len));
    }
    TEST_ASSERT_EQUAL_INT(YAN_SEMANTIC_OK, yan_semantic_sha256_final(&h, out));
}
static void to_hex(const uint8_t d[32], char out[65])
{
    static const char hex[] = "0123456789abcdef";
    for (unsigned i = 0; i < 32u; ++i) { out[2u * i] = hex[d[i] >> 4]; out[2u * i + 1u] = hex[d[i] & 15u]; }
    out[64] = '\0';
}
static void test_parse_valid_and_dedup(void)
{
    YanNoteTagFilter f; uint8_t kw[1024]; uint32_t kl = 0;
    const char *q1 = "  tag:os  irq   tag:riscv tag:os  timer -flag ";
    TEST_ASSERT_TRUE(yan_mcp_term_search_parse((const uint8_t *)q1, (uint32_t)strlen(q1), NULL, NULL, 0, &f, kw, &kl));
    TEST_ASSERT_EQUAL_UINT16(2, f.count);
    TEST_ASSERT_EQUAL_MEMORY("os", f.tag[0], 2);
    TEST_ASSERT_EQUAL_MEMORY("riscv", f.tag[1], 5);
    TEST_ASSERT_EQUAL_STRING("irq timer -flag", (const char *)kw);

    /* Mixed structured tags + inline tag: preserves first-seen dedup order. */
    uint8_t stags[17][64]; uint16_t slens[17];
    const uint8_t (*stags_c)[64] = (const uint8_t (*)[64])stags;
    memset(stags, 0, sizeof stags);
    memcpy(stags[0], "riscv", 5); slens[0] = 5;
    memcpy(stags[1], "mm", 2); slens[1] = 2;
    const char *q2 = "tag:os tag:mm 中断";
    TEST_ASSERT_TRUE(yan_mcp_term_search_parse((const uint8_t *)q2, (uint32_t)strlen(q2), stags_c, slens, 2, &f, kw, &kl));
    TEST_ASSERT_EQUAL_UINT16(3, f.count);
    TEST_ASSERT_EQUAL_MEMORY("riscv", f.tag[0], 5);
    TEST_ASSERT_EQUAL_MEMORY("mm", f.tag[1], 2);
    TEST_ASSERT_EQUAL_MEMORY("os", f.tag[2], 2);
    TEST_ASSERT_EQUAL_STRING("中断", (const char *)kw);

    /* 17 repeated structured tags are legal. */
    for (int i = 0; i < 17; ++i) { memcpy(stags[i], "dup", 3); slens[i] = 3; }
    TEST_ASSERT_TRUE(yan_mcp_term_search_parse((const uint8_t *)"tag:dup irq", 11, stags_c, slens, 17, &f, kw, &kl));
    TEST_ASSERT_EQUAL_UINT16(1, f.count);

    /* 16 distinct + 1 duplicate via query is legal; quote inside tag suffix is legal; TAG: is literal. */
    for (int i = 0; i < 15; ++i) {
        int n = snprintf((char *)stags[i], 64, "t%02d", i);
        slens[i] = (uint16_t)n;
    }
    const char *q3 = "tag:a\"b TAG:os tag:t00 irq";
    TEST_ASSERT_TRUE(yan_mcp_term_search_parse((const uint8_t *)q3, (uint32_t)strlen(q3), stags_c, slens, 15, &f, kw, &kl));
    TEST_ASSERT_EQUAL_UINT16(16, f.count);
    TEST_ASSERT_EQUAL_MEMORY("a\"b", f.tag[15], 3);
    TEST_ASSERT_EQUAL_STRING("TAG:os irq", (const char *)kw);

    /* Outer-quoted query does NOT extract tag:, keeps structured tags, allows leading '-'. */
    memcpy(stags[0], "keep", 4); slens[0] = 4;
    const char *q4 = "  \"tag:os -irq\"  ";
    TEST_ASSERT_TRUE(yan_mcp_term_search_parse((const uint8_t *)q4, (uint32_t)strlen(q4), stags_c, slens, 1, &f, kw, &kl));
    TEST_ASSERT_EQUAL_UINT16(1, f.count);
    TEST_ASSERT_EQUAL_MEMORY("keep", f.tag[0], 4);
    TEST_ASSERT_EQUAL_STRING("tag:os -irq", (const char *)kw);

    /* 17 ASCII-folded duplicate keyword groups succeed. */
    const char *q5 = "a A a A a A a A a A a A a A a A a";
    TEST_ASSERT_TRUE(yan_mcp_term_search_parse((const uint8_t *)q5, (uint32_t)strlen(q5), NULL, NULL, 0, &f, kw, &kl));
}
static void test_parse_rejections(void)
{
    YanNoteTagFilter f; uint8_t kw[1024]; uint32_t kl = 0;
    uint8_t stags[17][64]; uint16_t slens[17];
    const uint8_t (*stags_c)[64] = (const uint8_t (*)[64])stags;
    memset(stags, 0, sizeof stags);
    memcpy(stags[0], "os", 2); slens[0] = 2;
    const char *bad[] = {
        "", "   ", "tag:os", "tag:os tag:riscv", "tag: irq", "tag:bad\tval irq",
        "-irq", "tag:os -irq", "foo\"bar", "tag:os foo\"bar", "\"\"", "\"unclosed",
        "\"a\" \"b\"", "\"a\"\"b\"", "...", "\"...\"", "irq\nirq", "irq\rirq",
        "a b c d e f g h i j k l m n o p q"
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        TEST_ASSERT_FALSE_MESSAGE(
            yan_mcp_term_search_parse((const uint8_t *)bad[i], (uint32_t)strlen(bad[i]),
                                      stags_c, slens, 1, &f, kw, &kl),
            bad[i]);
    }
    /* NUL byte & invalid UTF-8 & 1024 bytes & word > 255. */
    TEST_ASSERT_FALSE(yan_mcp_term_search_parse((const uint8_t *)"a\0b", 3, NULL, NULL, 0, &f, kw, &kl));
    TEST_ASSERT_FALSE(yan_mcp_term_search_parse((const uint8_t *)"\xff", 1, NULL, NULL, 0, &f, kw, &kl));
    uint8_t longq[1024]; memset(longq, 'a', sizeof longq);
    TEST_ASSERT_FALSE(yan_mcp_term_search_parse(longq, 1024, NULL, NULL, 0, &f, kw, &kl));
    TEST_ASSERT_FALSE(yan_mcp_term_search_parse(longq, 256, NULL, NULL, 0, &f, kw, &kl));
    /* 17 distinct tags across structured + inline fail. */
    for (int i = 0; i < 16; ++i) slens[i] = (uint16_t)snprintf((char *)stags[i], 64, "k%02d", i);
    TEST_ASSERT_FALSE(yan_mcp_term_search_parse((const uint8_t *)"tag:k16 irq", 11, stags_c, slens, 16, &f, kw, &kl));
    for (int i = 0; i < 17; ++i) slens[i] = (uint16_t)snprintf((char *)stags[i], 64, "x%02d", i);
    TEST_ASSERT_FALSE(yan_mcp_term_search_parse((const uint8_t *)"irq", 3, stags_c, slens, 17, &f, kw, &kl));
}
static void test_execute_tags_bad_header_skipped_and_errors(void)
{
    char p_ok[192], p_bad[192], p_v99[192], p_corrupt[192], p_miss[192];
    snprintf(p_ok, sizeof p_ok, "%s/ok.img", tmp_dir);
    snprintf(p_bad, sizeof p_bad, "%s/bad.img", tmp_dir);
    snprintf(p_v99, sizeof p_v99, "%s/v99.img", tmp_dir);
    snprintf(p_corrupt, sizeof p_corrupt, "%s/corrupt.img", tmp_dir);
    snprintf(p_miss, sizeof p_miss, "%s/missing.img", tmp_dir);

    const char *n1 = "@yan-note 1\ntag: os\ntag: riscv\n@end\nirq timer irq\nother\n";
    const char *n2 = "@yan-note 1\ntag: os\n@end\nirq single\n";
    const char *nbad = "@yan-note 9\n@end\nirq broken\n";
    const uint8_t nbin[] = {'i','r','q',0,'b'};
    FixtureFile f_ok[] = {
        {"n1", (const uint8_t *)n1, (uint32_t)strlen(n1), 0},
        {"n2", (const uint8_t *)n2, (uint32_t)strlen(n2), 1},
        {"bin", nbin, (uint32_t)sizeof nbin, 2}
    };
    FixtureFile f_bad[] = {
        {"n1", (const uint8_t *)n1, (uint32_t)strlen(n1), 0},
        {"nbad", (const uint8_t *)nbad, (uint32_t)strlen(nbad), 1},
        {"bin", nbin, (uint32_t)sizeof nbin, 2}
    };
    write_image(p_ok, 1u, 63u, f_ok, 3);
    write_image(p_bad, 1u, 63u, f_bad, 3);
    write_image(p_v99, 99u, 63u, f_ok, 1);
    int cfd = open(p_corrupt, O_CREAT | O_TRUNC | O_WRONLY, 0600);
    TEST_ASSERT_TRUE(cfd >= 0);
    TEST_ASSERT_EQUAL_INT(10, (int)write(cfd, "BADIMAGE00", 10));
    TEST_ASSERT_EQUAL_INT(0, close(cfd));

    char *payload = NULL; size_t len = 0; uint8_t sha[32]; char hex[65];
    expected_sha(f_ok, 3, sha); to_hex(sha, hex);
    /* Untagged query on bad-header image succeeds (header not parsed!). */
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_OK,
        yan_mcp_term_search_execute(p_bad, (const uint8_t *)"irq", 3, NULL, NULL, 0, NULL, NULL, &payload, &len));
    yyjson_doc *doc = yyjson_read(payload, len, 0);
    TEST_ASSERT_NOT_NULL(doc);
    yyjson_val *root = yyjson_doc_get_root(doc);
    TEST_ASSERT_EQUAL_UINT64(2, yyjson_get_uint(yyjson_obj_get(root, "total")));
    TEST_ASSERT_EQUAL_UINT64(1, yyjson_get_uint(yyjson_obj_get(root, "skipped")));
    yyjson_doc_free(doc); free(payload); payload = NULL;

    /* Tagged query on bad-header image returns METADATA even when nbad lacks tag! */
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_METADATA,
        yan_mcp_term_search_execute(p_bad, (const uint8_t *)"tag:riscv irq", 13, NULL, NULL, 0, NULL, NULL, &payload, &len));
    TEST_ASSERT_NULL(payload);

    /* STALE beats METADATA before scanning. */
    uint8_t wrong[32] = {0};
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_MCP_TERM_SEARCH_STALE,
        yan_mcp_term_search_execute(p_bad, (const uint8_t *)"tag:riscv irq", 13, NULL, NULL, 0, wrong, NULL, &payload, &len),
        "mcp_term_search_pre_stale");

    /* Tagged AND query on ok.img matches only n1, emits exact schema & sha. */
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_OK,
        yan_mcp_term_search_execute(p_ok, (const uint8_t *)"tag:os tag:riscv irq", 20, NULL, NULL, 0, sha, NULL, &payload, &len));
    doc = yyjson_read(payload, len, 0);
    TEST_ASSERT_NOT_NULL(doc); root = yyjson_doc_get_root(doc);
    TEST_ASSERT_EQUAL_STRING("term_search", yyjson_get_str(yyjson_obj_get(root, "operation")));
    TEST_ASSERT_EQUAL_STRING(hex, yyjson_get_str(yyjson_obj_get(root, "source_sha256")));
    TEST_ASSERT_EQUAL_STRING("tag:os tag:riscv irq", yyjson_get_str(yyjson_obj_get(root, "query")));
    TEST_ASSERT_EQUAL_UINT64(2, yyjson_arr_size(yyjson_obj_get(root, "tags")));
    TEST_ASSERT_EQUAL_UINT64(1, yyjson_get_uint(yyjson_obj_get(root, "total")));
    TEST_ASSERT_EQUAL_UINT64(1, yyjson_get_uint(yyjson_obj_get(root, "shown")));
    TEST_ASSERT_EQUAL_UINT64(1, yyjson_get_uint(yyjson_obj_get(root, "skipped")));
    yyjson_val *r0 = yyjson_arr_get(yyjson_obj_get(root, "results"), 0);
    TEST_ASSERT_EQUAL_STRING("n1", yyjson_get_str(yyjson_obj_get(r0, "file")));
    TEST_ASSERT_EQUAL_UINT64(5, yyjson_get_uint(yyjson_obj_get(r0, "line")));
    TEST_ASSERT_EQUAL_UINT64(2, yyjson_get_uint(yyjson_obj_get(r0, "score")));
    TEST_ASSERT_EQUAL_STRING("irq timer irq", yyjson_get_str(yyjson_obj_get(r0, "snippet")));
    TEST_ASSERT_FALSE(yyjson_get_bool(yyjson_obj_get(r0, "left_truncated")));
    TEST_ASSERT_FALSE(yyjson_get_bool(yyjson_obj_get(r0, "right_truncated")));
    yyjson_doc_free(doc); free(payload); payload = NULL;

    /* Error order: INVALID beats NOT_FOUND; NOT_FOUND, CORRUPT, UNSUPPORTED, pre-cancel IO. */
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_INVALID,
        yan_mcp_term_search_execute(p_miss, (const uint8_t *)"tag:os", 6, NULL, NULL, 0, NULL, NULL, &payload, &len));
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_NOT_FOUND,
        yan_mcp_term_search_execute(p_miss, (const uint8_t *)"irq", 3, NULL, NULL, 0, NULL, NULL, &payload, &len));
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_CORRUPT,
        yan_mcp_term_search_execute(p_corrupt, (const uint8_t *)"irq", 3, NULL, NULL, 0, NULL, NULL, &payload, &len));
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_UNSUPPORTED,
        yan_mcp_term_search_execute(p_v99, (const uint8_t *)"irq", 3, NULL, NULL, 0, NULL, NULL, &payload, &len));
    volatile sig_atomic_t cancel = 1;
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_IO,
        yan_mcp_term_search_execute(p_ok, (const uint8_t *)"irq", 3, NULL, NULL, 0, NULL, &cancel, &payload, &len));

    /* Mid-query cancel and post-identity STALE via deterministic wrapper. */
    cancel = 0; hook_cancel_flag = &cancel;
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_IO,
        yan_mcp_term_search_execute(p_ok, (const uint8_t *)"irq", 3, NULL, NULL, 0, NULL, &cancel, &payload, &len));
    hook_flip_path = p_ok;
    TEST_ASSERT_EQUAL_INT_MESSAGE(YAN_MCP_TERM_SEARCH_STALE,
        yan_mcp_term_search_execute(p_ok, (const uint8_t *)"irq", 3, NULL, NULL, 0, NULL, NULL, &payload, &len),
        "mcp_term_search_post_stale");
}
static void test_v2_4095_capacity_and_tool_schema(void)
{
    char p_v2[192];
    snprintf(p_v2, sizeof p_v2, "%s/v2.img", tmp_dir);
    const char *body = "@yan-note 1\ntag: highslot\n@end\nneedle match\n";
    FixtureFile f[] = {{"deep", (const uint8_t *)body, (uint32_t)strlen(body), 4000u}};
    write_image(p_v2, 2u, 4095u, f, 1);
    char *payload = NULL; size_t len = 0;
    TEST_ASSERT_EQUAL_INT(YAN_MCP_TERM_SEARCH_OK,
        yan_mcp_term_search_execute(p_v2, (const uint8_t *)"tag:highslot needle", 19, NULL, NULL, 0, NULL, NULL, &payload, &len));
    yyjson_doc *doc = yyjson_read(payload, len, 0);
    TEST_ASSERT_NOT_NULL(doc);
    yyjson_val *r0 = yyjson_arr_get(yyjson_obj_get(yyjson_doc_get_root(doc), "results"), 0);
    TEST_ASSERT_EQUAL_STRING("deep", yyjson_get_str(yyjson_obj_get(r0, "file")));
    TEST_ASSERT_EQUAL_UINT64(4, yyjson_get_uint(yyjson_obj_get(r0, "line")));
    yyjson_doc_free(doc); free(payload);

    const char *schema = yan_mcp_term_search_tool_json();
    TEST_ASSERT_NOT_NULL(schema);
    doc = yyjson_read(schema, strlen(schema), 0);
    TEST_ASSERT_NOT_NULL(doc);
    yyjson_val *root = yyjson_doc_get_root(doc);
    TEST_ASSERT_EQUAL_STRING("yanos_term_search", yyjson_get_str(yyjson_obj_get(root, "name")));
    TEST_ASSERT_FALSE(yyjson_get_bool(yyjson_obj_get(yyjson_obj_get(root, "inputSchema"), "additionalProperties")));
    TEST_ASSERT_FALSE(yyjson_get_bool(yyjson_obj_get(yyjson_obj_get(root, "outputSchema"), "additionalProperties")));
    TEST_ASSERT_NULL(yyjson_obj_get(yyjson_obj_get(yyjson_obj_get(yyjson_obj_get(root, "inputSchema"), "properties"), "tags"), "maxItems"));
    TEST_ASSERT_EQUAL_UINT64(16, yyjson_get_uint(yyjson_obj_get(yyjson_obj_get(yyjson_obj_get(yyjson_obj_get(root, "outputSchema"), "properties"), "tags"), "maxItems")));
    yyjson_val *ann = yyjson_obj_get(root, "annotations");
    TEST_ASSERT_TRUE(yyjson_get_bool(yyjson_obj_get(ann, "readOnlyHint")));
    TEST_ASSERT_FALSE(yyjson_get_bool(yyjson_obj_get(ann, "destructiveHint")));
    TEST_ASSERT_TRUE(yyjson_get_bool(yyjson_obj_get(ann, "idempotentHint")));
    TEST_ASSERT_FALSE(yyjson_get_bool(yyjson_obj_get(ann, "openWorldHint")));
    yyjson_doc_free(doc);
}
int main(void)
{
    strcpy(tmp_dir, "/tmp/yan-mcp-ts-XXXXXX");
    TEST_ASSERT_NOT_NULL(mkdtemp(tmp_dir));
    UNITY_BEGIN();
    RUN_TEST(test_parse_valid_and_dedup);
    RUN_TEST(test_parse_rejections);
    RUN_TEST(test_execute_tags_bad_header_skipped_and_errors);
    RUN_TEST(test_v2_4095_capacity_and_tool_schema);
    int rc = UNITY_END();
    const char *names[] = {"ok.img", "bad.img", "v99.img", "corrupt.img", "v2.img"};
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) {
        char p[192]; snprintf(p, sizeof p, "%s/%s", tmp_dir, names[i]);
        (void)unlink(p);
    }
    (void)rmdir(tmp_dir);
    return rc;
}
