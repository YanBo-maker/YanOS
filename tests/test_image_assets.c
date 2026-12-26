#define _XOPEN_SOURCE 700
#include "image_assets.h"
#include "note_write.h"
#include "semantic_posix.h"
#include "semantic_sha256.h"
#include "unity.h"
#include "yanfs.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char tmp_root[256];
static char image_path[320];
static char import_dir[320];
static int mutate_on_read;

ssize_t __real_read(int fd, void *buf, size_t count);
ssize_t __wrap_read(int fd, void *buf, size_t count)
{
    ssize_t n = __real_read(fd, buf, count);
    if (mutate_on_read && n > 0 && count == 12u) {
        mutate_on_read = 0;
        bool committed = false;
        (void)yan_image_write_raw_locked(image_path, false, "race.txt",
                                         (const uint8_t *)"r\n", 2u, &committed);
    }
    return n;
}

static const uint8_t PNG_MAGIC[] = {0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,'P','N','G','!'};
static const uint8_t JPG_MAGIC[] = {0xff,0xd8,0xff,0xe0,'J','P','G'};
static const uint8_t WEBP_MAGIC[] = {'R','I','F','F',0x04,0,0,0,'W','E','B','P','V','P','8',' '};
static const uint8_t GIF_MAGIC[] = {'G','I','F','8','9','a',1,0,1,0};

static void remove_tree(const char *path)
{
    struct stat st;
    if (lstat(path, &st) != 0) return;
    if (S_ISDIR(st.st_mode)) {
        DIR *dir = opendir(path);
        if (dir != NULL) {
            struct dirent *e;
            while ((e = readdir(dir)) != NULL) {
                if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
                char child[1024];
                snprintf(child, sizeof child, "%s/%s", path, e->d_name);
                remove_tree(child);
            }
            closedir(dir);
        }
        rmdir(path);
    } else {
        unlink(path);
    }
}

static void write_file_bytes(const char *path, const uint8_t *data, size_t len, mode_t mode)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(0, fd);
    size_t off = 0;
    while (off < len) {
        ssize_t n = write(fd, data + off, len - off);
        TEST_ASSERT_GREATER_THAN_INT(0, n);
        off += (size_t)n;
    }
    TEST_ASSERT_EQUAL_INT(0, close(fd));
}

static void write_import(const char *name, const uint8_t *data, size_t len)
{
    char p[512];
    snprintf(p, sizeof p, "%s/%s", import_dir, name);
    write_file_bytes(p, data, len, 0644);
}

static void make_image(const char *path, uint32_t dir_blocks, uint32_t blocks)
{
    uint8_t *bytes = calloc(blocks, YAN_FS_BLOCK_SIZE);
    TEST_ASSERT_NOT_NULL(bytes);
    TEST_ASSERT_EQUAL(YAN_FS_OK, dir_blocks == 1u
        ? yan_fs_format_metadata(bytes, blocks)
        : yan_fs_format_directory(bytes, dir_blocks, blocks));
    write_file_bytes(path, bytes, (size_t)blocks * YAN_FS_BLOCK_SIZE, 0644);
    free(bytes);
}

static void get_digest(const char *path, uint8_t out[32])
{
    YanSemanticPosix a = {0};
    a.image_fd = a.index_fd = -1;
    TEST_ASSERT_EQUAL(YAN_IMAGE_OPEN_OK, yan_semantic_posix_open_image_ex(&a, path));
    YanSemanticSource src;
    yan_semantic_posix_bind_source(&a, &src);
    TEST_ASSERT_EQUAL(YAN_SEMANTIC_OK, yan_semantic_source_digest(&src, out));
    TEST_ASSERT_EQUAL(YAN_SEMANTIC_OK, yan_semantic_posix_cleanup(&a));
}

static void sha256_hex_str(const uint8_t *data, size_t len, char out[65])
{
    static const char hex[] = "0123456789abcdef";
    YanSemanticSha256 h = {0};
    uint8_t d[32];
    TEST_ASSERT_EQUAL(YAN_SEMANTIC_OK, yan_semantic_sha256_init(&h));
    TEST_ASSERT_EQUAL(YAN_SEMANTIC_OK, yan_semantic_sha256_update(&h, data, len));
    TEST_ASSERT_EQUAL(YAN_SEMANTIC_OK, yan_semantic_sha256_final(&h, d));
    for (unsigned i = 0; i < 32u; ++i) {
        out[2u * i] = hex[d[i] >> 4];
        out[2u * i + 1u] = hex[d[i] & 15u];
    }
    out[64] = '\0';
}

static YanImageImportOptions make_opts(const char *img, const char *dir,
    const char *src, const char *name, bool dry_run, const uint8_t *expected)
{
    YanImageImportOptions o = {0};
    o.image = img;
    o.import_dir = dir;
    o.source_name = src;
    o.name = name;
    o.dry_run = dry_run;
    if (expected != NULL) {
        o.has_expected_source = true;
        memcpy(o.expected_source, expected, 32u);
    }
    return o;
}

static void import_ok(const char *src_name, const char *name, const uint8_t *data, size_t len)
{
    write_import(src_name, data, len);
    uint8_t d[32];
    get_digest(image_path, d);
    YanImageImportOptions o = make_opts(image_path, import_dir, src_name, name, false, d);
    YanImageImportResult res = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &res));
    TEST_ASSERT_TRUE(res.committed);
    yan_image_assets_import_free(&res);
}

void setUp(void)
{
    snprintf(tmp_root, sizeof tmp_root, "/tmp/yan-img-assets-XXXXXX");
    TEST_ASSERT_NOT_NULL(mkdtemp(tmp_root));
    snprintf(image_path, sizeof image_path, "%s/notes.img", tmp_root);
    snprintf(import_dir, sizeof import_dir, "%s/import", tmp_root);
    TEST_ASSERT_EQUAL_INT(0, mkdir(import_dir, 0700));
    make_image(image_path, 1u, 64u);
}

void tearDown(void)
{
    remove_tree(tmp_root);
}

static void test_four_formats_permissions_list_and_read(void)
{
    const struct { const char *src, *dst, *mime; const uint8_t *data; size_t len; } cases[] = {
        {"s1.bin", "a.png", "image/png", PNG_MAGIC, sizeof PNG_MAGIC},
        {"s2.bin", "b.jpg", "image/jpeg", JPG_MAGIC, sizeof JPG_MAGIC},
        {"s3.bin", "c.jpeg", "image/jpeg", JPG_MAGIC, sizeof JPG_MAGIC},
        {"s4.bin", "d.webp", "image/webp", WEBP_MAGIC, sizeof WEBP_MAGIC},
        {"s5.bin", "e.gif", "image/gif", GIF_MAGIC, sizeof GIF_MAGIC},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        write_import(cases[i].src, cases[i].data, cases[i].len);
        YanImageImportOptions dry = make_opts(image_path, import_dir, cases[i].src, cases[i].dst, true, NULL);
        YanImageImportResult dr = {0};
        TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&dry, &dr));
        TEST_ASSERT_TRUE(dr.dry_run);
        TEST_ASSERT_FALSE(dr.committed);
        TEST_ASSERT_NOT_NULL(dr.new_index);
        TEST_ASSERT_NOT_NULL(strstr((const char *)dr.new_index, cases[i].dst));
        yan_image_assets_import_free(&dr);

        char assets[512];
        snprintf(assets, sizeof assets, "%s.assets", image_path);
        if (i == 0) TEST_ASSERT_EQUAL_INT(-1, access(assets, F_OK));

        import_ok(cases[i].src, cases[i].dst, cases[i].data, cases[i].len);
        struct stat st;
        TEST_ASSERT_EQUAL_INT(0, stat(assets, &st));
        TEST_ASSERT_EQUAL_UINT(0700u, st.st_mode & 0777u);
        char imgdir[768], asset[1024];
        snprintf(imgdir, sizeof imgdir, "%s/img", assets);
        snprintf(asset, sizeof asset, "%s/%s", imgdir, cases[i].dst);
        TEST_ASSERT_EQUAL_INT(0, stat(imgdir, &st));
        TEST_ASSERT_EQUAL_UINT(0700u, st.st_mode & 0777u);
        TEST_ASSERT_EQUAL_INT(0, stat(asset, &st));
        TEST_ASSERT_EQUAL_UINT(0600u, st.st_mode & 0777u);

        YanImageAssetRead rd = {0};
        TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_read(image_path, cases[i].dst, NULL, NULL, &rd));
        TEST_ASSERT_EQUAL_STRING(cases[i].mime, rd.mime_type);
        TEST_ASSERT_EQUAL_UINT32(cases[i].len, rd.bytes);
        TEST_ASSERT_EQUAL_MEMORY(cases[i].data, rd.data, cases[i].len);
        char expected_hex[65];
        sha256_hex_str(cases[i].data, cases[i].len, expected_hex);
        TEST_ASSERT_EQUAL_STRING(expected_hex, rd.sha256);
        yan_image_assets_read_free(&rd);
    }
    YanImageAssetList list = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_list(image_path, 0u, NULL, NULL, &list));
    TEST_ASSERT_EQUAL_UINT32(5u, list.total);
    TEST_ASSERT_EQUAL_UINT32(5u, list.shown);
    TEST_ASSERT_TRUE(list.complete);
    TEST_ASSERT_EQUAL_UINT32(5u, list.next_offset);
    TEST_ASSERT_EQUAL_STRING("a.png", list.images[0].name);
    TEST_ASSERT_EQUAL_STRING("e.gif", list.images[4].name);
}

static void test_preflight_traversal_dependency_and_list_empty(void)
{
    char lock_path[512];
    snprintf(lock_path, sizeof lock_path, "%s.lock", image_path);
    const char *bad_names[] = {"../a.png", "sub/a.png", "sub\\a.png", ".", "..", "img.index", "a.svg", "a.PNG", "abcdefghijklmnopqrstuvwxyz12.png", ""};
    uint8_t zero[32] = {0};
    for (size_t i = 0; i < sizeof bad_names / sizeof bad_names[0]; ++i) {
        YanImageImportOptions o = make_opts(image_path, NULL, "ok.bin", bad_names[i], false, zero);
        YanImageImportResult r = {0};
        TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID, yan_image_assets_import(&o, &r));
        YanImageAssetRead rd = {0};
        TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID, yan_image_assets_read(image_path, bad_names[i], NULL, NULL, &rd));
    }
    YanImageImportOptions miss_exp = make_opts(image_path, NULL, "ok.bin", "a.png", false, NULL);
    YanImageImportResult r = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID, yan_image_assets_import(&miss_exp, &r));

    YanImageImportOptions dep = make_opts(image_path, NULL, "ok.bin", "a.png", false, zero);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_DEPENDENCY, yan_image_assets_import(&dep, &r));
    dep.import_dir = "";
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_DEPENDENCY, yan_image_assets_import(&dep, &r));

    YanImageImportOptions bad_src = make_opts(image_path, import_dir, "../x.png", "a.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID, yan_image_assets_import(&bad_src, &r));
    TEST_ASSERT_EQUAL_INT(-1, access(lock_path, F_OK));

    YanImageAssetList list;
    memset(&list, 0x5a, sizeof list);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID, yan_image_assets_list(image_path, 1u, NULL, NULL, &list));
    TEST_ASSERT_EQUAL_UINT32(0u, list.total);
    TEST_ASSERT_EQUAL_UINT32(0u, list.offset);
    memset(&list, 0x5a, sizeof list);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID, yan_image_assets_list(image_path, 1025u, zero, NULL, &list));
    TEST_ASSERT_EQUAL_UINT32(0u, list.total);
    YanImageAssetRead dirty_rd;
    memset(&dirty_rd, 0x5a, sizeof dirty_rd);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID, yan_image_assets_read(image_path, "bad.svg", NULL, NULL, &dirty_rd));
    TEST_ASSERT_NULL(dirty_rd.data);
    TEST_ASSERT_EQUAL_UINT32(0u, dirty_rd.bytes);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_list(image_path, 0u, NULL, NULL, &list));
    TEST_ASSERT_EQUAL_UINT32(0u, list.total);
    TEST_ASSERT_EQUAL_UINT32(0u, list.shown);
    TEST_ASSERT_TRUE(list.complete);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID, yan_image_assets_list(image_path, 1u, list.source_sha256, NULL, &list));

    YanImageAssetRead rd = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_NOT_FOUND, yan_image_assets_read(image_path, "missing.png", NULL, NULL, &rd));
}

static void test_magic_and_size_bounds(void)
{
    uint8_t html[] = "<html>not a png</html>";
    write_import("bad.bin", html, sizeof html - 1u);
    YanImageImportOptions o = make_opts(image_path, import_dir, "bad.bin", "a.png", true, NULL);
    YanImageImportResult r = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID_IMAGE, yan_image_assets_import(&o, &r));

    write_import("png.bin", PNG_MAGIC, sizeof PNG_MAGIC);
    o = make_opts(image_path, import_dir, "png.bin", "a.jpg", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID_IMAGE, yan_image_assets_import(&o, &r));

    write_import("zero.bin", (const uint8_t *)"", 0u);
    o = make_opts(image_path, import_dir, "zero.bin", "a.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID_IMAGE, yan_image_assets_import(&o, &r));

    write_import("short.webp", WEBP_MAGIC, 11u);
    o = make_opts(image_path, import_dir, "short.webp", "a.webp", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_INVALID_IMAGE, yan_image_assets_import(&o, &r));

    /* Exact 1 MiB PNG succeeds; 1 MiB + 1 byte returns TOO_LARGE. */
    uint8_t *big = calloc(1u, YAN_IMAGE_MAX_BYTES + 1u);
    TEST_ASSERT_NOT_NULL(big);
    memcpy(big, PNG_MAGIC, sizeof PNG_MAGIC);
    big[YAN_IMAGE_MAX_BYTES - 1u] = 0x5au;
    write_import("max.png", big, YAN_IMAGE_MAX_BYTES);
    uint8_t d[32];
    get_digest(image_path, d);
    o = make_opts(image_path, import_dir, "max.png", "max.png", false, d);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &r));
    yan_image_assets_import_free(&r);
    YanImageAssetRead rd = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_read(image_path, "max.png", NULL, NULL, &rd));
    TEST_ASSERT_EQUAL_UINT32(YAN_IMAGE_MAX_BYTES, rd.bytes);
    TEST_ASSERT_EQUAL_MEMORY(big, rd.data, YAN_IMAGE_MAX_BYTES);
    yan_image_assets_read_free(&rd);

    /* Separate fresh image for 1 MiB + 1 check (image above is 256 KiB metadata only). */
    write_import("over.png", big, YAN_IMAGE_MAX_BYTES + 1u);
    o = make_opts(image_path, import_dir, "over.png", "over.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_TOO_LARGE, yan_image_assets_import(&o, &r));
    free(big);
}

static void test_symlinks_and_fifos(void)
{
    char target_img[512], alias_img[512], sym_src[512], sym_dir[512], fifo_path[512];
    snprintf(target_img, sizeof target_img, "%s/real.img", tmp_root);
    snprintf(alias_img, sizeof alias_img, "%s/alias.img", tmp_root);
    snprintf(sym_src, sizeof sym_src, "%s/link.bin", import_dir);
    snprintf(sym_dir, sizeof sym_dir, "%s/linkdir", tmp_root);
    snprintf(fifo_path, sizeof fifo_path, "%s/pipe.bin", import_dir);
    make_image(target_img, 1u, 16u);
    TEST_ASSERT_EQUAL_INT(0, symlink(target_img, alias_img));
    write_import("real.bin", PNG_MAGIC, sizeof PNG_MAGIC);
    char real_src[512];
    snprintf(real_src, sizeof real_src, "%s/real.bin", import_dir);
    TEST_ASSERT_EQUAL_INT(0, symlink(real_src, sym_src));
    TEST_ASSERT_EQUAL_INT(0, symlink(import_dir, sym_dir));
    TEST_ASSERT_EQUAL_INT(0, mkfifo(fifo_path, 0600));

    /* Single realpath: alias.img resolves to real.img, using real.img.assets. */
    uint8_t d[32];
    get_digest(alias_img, d);
    YanImageImportOptions o = make_opts(alias_img, import_dir, "real.bin", "a.png", false, d);
    YanImageImportResult r = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &r));
    yan_image_assets_import_free(&r);
    char real_assets[768], alias_assets[768];
    snprintf(real_assets, sizeof real_assets, "%s.assets/img/a.png", target_img);
    snprintf(alias_assets, sizeof alias_assets, "%s.assets", alias_img);
    TEST_ASSERT_EQUAL_INT(0, access(real_assets, F_OK));
    TEST_ASSERT_EQUAL_INT(-1, access(alias_assets, F_OK));

    /* Direct write_raw_locked refuses symlink image via O_NOFOLLOW. */
    bool committed = true;
    TEST_ASSERT_EQUAL(YAN_FS_IO, yan_image_write_raw_locked(alias_img, false, "x.txt", (const uint8_t *)"x", 1u, &committed));
    TEST_ASSERT_FALSE(committed);

    /* Symlinked import dir, regular-file/FIFO import dir, import source, and FIFO source/image all return IO. */
    o = make_opts(image_path, sym_dir, "real.bin", "a.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    o = make_opts(image_path, real_src, "real.bin", "a.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    o = make_opts(image_path, fifo_path, "real.bin", "a.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    char file_sub[768], missing_dir[768];
    snprintf(file_sub, sizeof file_sub, "%s/sub", real_src);
    snprintf(missing_dir, sizeof missing_dir, "%s/no-such-dir", tmp_root);
    o = make_opts(image_path, file_sub, "real.bin", "a.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_NOT_FOUND, yan_image_assets_import(&o, &r));
    o = make_opts(image_path, missing_dir, "real.bin", "a.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_NOT_FOUND, yan_image_assets_import(&o, &r));
    o = make_opts(image_path, import_dir, "link.bin", "a.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    o = make_opts(image_path, import_dir, "pipe.bin", "a.png", true, NULL);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    YanImageAssetRead rd = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_read(fifo_path, "a.png", NULL, NULL, &rd));
    TEST_ASSERT_EQUAL(YAN_FS_IO, yan_image_write_raw_locked(fifo_path, false, "x.txt", (const uint8_t *)"x", 1u, &committed));

    /* Symlinked .assets, .assets/img, and .assets/img/a.png return IO. */
    import_ok("real.bin", "a.png", PNG_MAGIC, sizeof PNG_MAGIC);
    char assets[512], imgdir[768], asset[1024], moved[512];
    snprintf(assets, sizeof assets, "%s.assets", image_path);
    snprintf(imgdir, sizeof imgdir, "%s/img", assets);
    snprintf(asset, sizeof asset, "%s/a.png", imgdir);
    snprintf(moved, sizeof moved, "%s/moved", tmp_root);
    TEST_ASSERT_EQUAL_INT(0, rename(assets, moved));
    TEST_ASSERT_EQUAL_INT(0, symlink(moved, assets));
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));
    get_digest(image_path, d);
    o = make_opts(image_path, import_dir, "real.bin", "a.png", false, d);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_EQUAL_INT(0, unlink(assets));
    TEST_ASSERT_EQUAL_INT(0, rename(moved, assets));

    TEST_ASSERT_EQUAL_INT(0, rename(imgdir, moved));
    TEST_ASSERT_EQUAL_INT(0, symlink(moved, imgdir));
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));
    TEST_ASSERT_EQUAL_INT(0, unlink(imgdir));
    TEST_ASSERT_EQUAL_INT(0, rename(moved, imgdir));

    TEST_ASSERT_EQUAL_INT(0, rename(asset, moved));
    TEST_ASSERT_EQUAL_INT(0, symlink(moved, asset));
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_EQUAL_INT(0, unlink(asset));
    TEST_ASSERT_EQUAL_INT(0, mkfifo(asset, 0600));
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));

    /* Symlinked .lock returns IO on import. */
    char lock_p[512], lock_tgt[512];
    snprintf(lock_p, sizeof lock_p, "%s.lock", image_path);
    snprintf(lock_tgt, sizeof lock_tgt, "%s/fake.lock", tmp_root);
    write_file_bytes(lock_tgt, (const uint8_t *)"", 0u, 0600);
    (void)unlink(lock_p);
    TEST_ASSERT_EQUAL_INT(0, symlink(lock_tgt, lock_p));
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    (void)unlink(lock_p);
}

static void test_idempotent_repair_corrupt_exists_and_priority(void)
{
    import_ok("a.bin", "a.png", PNG_MAGIC, sizeof PNG_MAGIC);
    uint8_t digest[32], stale[32];
    get_digest(image_path, digest);
    memcpy(stale, digest, 32u);
    stale[0] ^= 0xffu;

    /* 1. Idempotent beats STALE (both dry_run and commit). */
    YanImageImportOptions o = make_opts(image_path, import_dir, "a.bin", "a.png", false, stale);
    YanImageImportResult r = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &r));
    TEST_ASSERT_TRUE(r.unchanged);
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_MEMORY(digest, r.source_sha256, 32u);
    yan_image_assets_import_free(&r);
    o.dry_run = true;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &r));
    TEST_ASSERT_TRUE(r.unchanged);
    TEST_ASSERT_EQUAL_STRING((const char *)r.old_index, (const char *)r.new_index);
    yan_image_assets_import_free(&r);

    /* 2. Different bytes same name -> EXISTS, and STALE beats EXISTS. */
    uint8_t png2[sizeof PNG_MAGIC];
    memcpy(png2, PNG_MAGIC, sizeof PNG_MAGIC);
    png2[sizeof png2 - 1u] ^= 1u;
    write_import("a2.bin", png2, sizeof png2);
    o = make_opts(image_path, import_dir, "a2.bin", "a.png", false, stale);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_STALE, yan_image_assets_import(&o, &r));
    o = make_opts(image_path, import_dir, "a2.bin", "a.png", false, digest);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_EXISTS, yan_image_assets_import(&o, &r));

    /* 3. Corrupt sidecar -> ASSET_CORRUPT (never overwritten); STALE beats it. */
    char asset[512];
    snprintf(asset, sizeof asset, "%s.assets/img/a.png", image_path);
    write_file_bytes(asset, png2, sizeof png2, 0600);
    YanImageAssetRead rd = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_ASSET_CORRUPT, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));
    o = make_opts(image_path, import_dir, "a.bin", "a.png", false, stale);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_STALE, yan_image_assets_import(&o, &r));
    o = make_opts(image_path, import_dir, "a.bin", "a.png", false, digest);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_ASSET_CORRUPT, yan_image_assets_import(&o, &r));

    /* Also verify size drift (truncated/extended) returns ASSET_CORRUPT. */
    write_file_bytes(asset, PNG_MAGIC, sizeof PNG_MAGIC - 1u, 0600);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_ASSET_CORRUPT, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));

    /* 4. Missing sidecar (delete entire .assets) -> ASSET_MISSING on read, repair on import. */
    char assets[512];
    snprintf(assets, sizeof assets, "%s.assets", image_path);
    remove_tree(assets);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_ASSET_MISSING, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));
    o = make_opts(image_path, import_dir, "a.bin", "a.png", false, stale);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_STALE, yan_image_assets_import(&o, &r));
    o = make_opts(image_path, import_dir, "a.bin", "a.png", true, digest);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &r));
    TEST_ASSERT_TRUE(r.repaired_asset);
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets, F_OK));
    yan_image_assets_import_free(&r);
    o.dry_run = false;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &r));
    TEST_ASSERT_TRUE(r.repaired_asset);
    TEST_ASSERT_TRUE(r.committed);
    TEST_ASSERT_EQUAL_MEMORY(digest, r.source_sha256, 32u);
    TEST_ASSERT_EQUAL_MEMORY(digest, r.previous_source_sha256, 32u);
    yan_image_assets_import_free(&r);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));
    TEST_ASSERT_EQUAL_MEMORY(PNG_MAGIC, rd.data, sizeof PNG_MAGIC);
    yan_image_assets_read_free(&rd);

    /* 5. Corrupt img.index beats STALE on import (R3.3); read checks STALE first (R3.2). */
    bool committed = false;
    TEST_ASSERT_EQUAL(YAN_FS_OK, yan_image_write_raw_locked(image_path, true, "img.index", (const uint8_t *)"bad\n", 4u, &committed));
    get_digest(image_path, digest);
    memcpy(stale, digest, 32u);
    stale[0] ^= 0xffu;
    o = make_opts(image_path, import_dir, "a.bin", "a.png", false, stale);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IMAGE_INDEX, yan_image_assets_import(&o, &r));
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_STALE, yan_image_assets_read(image_path, "a.png", stale, NULL, &rd));
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IMAGE_INDEX, yan_image_assets_read(image_path, "a.png", digest, NULL, &rd));
}

static void test_large_index_1024_limit_directory_full_and_cancel(void)
{
    /* 16385-byte note must still be rejected by yan_note_write (0035 invariant). */
    uint8_t *big_note = malloc(16385u);
    TEST_ASSERT_NOT_NULL(big_note);
    memset(big_note, 'a', 16385u);
    bool committed = false;
    TEST_ASSERT_EQUAL(YAN_FS_INVALID, yan_note_write(image_path, false, "big.txt", big_note, 16385u, &committed));
    free(big_note);

    /* Full 63-slot v1 image without img.index -> DIRECTORY_FULL, no .assets created. */
    char full_img[384], name[32];
    snprintf(full_img, sizeof full_img, "%s/full.img", tmp_root);
    make_image(full_img, 1u, 16u);
    for (uint32_t i = 0; i < 63u; ++i) {
        snprintf(name, sizeof name, "f%02u.txt", i);
        TEST_ASSERT_EQUAL(YAN_FS_OK, yan_image_write_raw_locked(full_img, false, name, NULL, 0u, &committed));
    }
    write_import("p.bin", PNG_MAGIC, sizeof PNG_MAGIC);
    uint8_t d[32], stale[32];
    get_digest(full_img, d);
    memcpy(stale, d, 32u);
    stale[0] ^= 1u;
    YanImageImportOptions o = make_opts(full_img, import_dir, "p.bin", "z.png", false, stale);
    YanImageImportResult r = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_STALE, yan_image_assets_import(&o, &r));
    o = make_opts(full_img, import_dir, "p.bin", "z.png", false, d);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_DIRECTORY_FULL, yan_image_assets_import(&o, &r));
    char full_assets[512];
    snprintf(full_assets, sizeof full_assets, "%s.assets", full_img);
    TEST_ASSERT_EQUAL_INT(-1, access(full_assets, F_OK));

    /* v2 image with 1023 entries (>80 KiB img.index), import 1024th OK, 1025th -> IMAGE_LIMIT. */
    char v2_img[512], hex[65];
    snprintf(v2_img, sizeof v2_img, "%s/v2.img", tmp_root);
    make_image(v2_img, 2u, 64u);
    sha256_hex_str(PNG_MAGIC, sizeof PNG_MAGIC, hex);
    char *idx_buf = malloc(1024u * 105u);
    TEST_ASSERT_NOT_NULL(idx_buf);
    size_t pos = 0;
    for (uint32_t i = 0; i < 1023u; ++i) {
        int n = snprintf(idx_buf + pos, 1024u * 105u - pos, "i%04u.png %zu %s\n", i, sizeof PNG_MAGIC, hex);
        TEST_ASSERT_GREATER_THAN_INT(0, n);
        pos += (size_t)n;
    }
    TEST_ASSERT_GREATER_THAN_UINT32(16384u, (uint32_t)pos);
    TEST_ASSERT_EQUAL(YAN_FS_OK, yan_image_write_raw_locked(v2_img, false, "img.index", (const uint8_t *)idx_buf, (uint32_t)pos, &committed));
    free(idx_buf);
    get_digest(v2_img, d);
    o = make_opts(v2_img, import_dir, "p.bin", "i1023.png", false, d);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &r));
    yan_image_assets_import_free(&r);

    YanImageAssetList list = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_list(v2_img, 0u, NULL, NULL, &list));
    TEST_ASSERT_EQUAL_UINT32(1024u, list.total);
    TEST_ASSERT_EQUAL_UINT32(20u, list.shown);
    TEST_ASSERT_FALSE(list.complete);
    TEST_ASSERT_EQUAL_UINT32(20u, list.next_offset);
    memcpy(d, list.source_sha256, 32u);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_list(v2_img, 1020u, d, NULL, &list));
    TEST_ASSERT_EQUAL_UINT32(4u, list.shown);
    TEST_ASSERT_TRUE(list.complete);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_list(v2_img, 1024u, d, NULL, &list));
    TEST_ASSERT_EQUAL_UINT32(0u, list.shown);
    TEST_ASSERT_TRUE(list.complete);

    memcpy(stale, d, 32u);
    stale[0] ^= 1u;
    o = make_opts(v2_img, import_dir, "p.bin", "z9999.png", false, stale);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_STALE, yan_image_assets_import(&o, &r));
    o = make_opts(v2_img, import_dir, "p.bin", "z9999.png", false, d);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IMAGE_LIMIT, yan_image_assets_import(&o, &r));

    /* Pre-set cancel returns IO with zeroed output. */
    volatile sig_atomic_t cancel = 1;
    YanImageAssetRead rd = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_list(v2_img, 0u, NULL, &cancel, &list));
    TEST_ASSERT_EQUAL_UINT32(0u, list.total);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_read(v2_img, "i1023.png", NULL, &cancel, &rd));
    TEST_ASSERT_NULL(rd.data);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_STALE, yan_image_assets_read(v2_img, "i1023.png", stale, NULL, &rd));

    /* Post-observation STALE (image modified between digest A and digest B during read). */
    import_ok("p.bin", "race.png", PNG_MAGIC, sizeof PNG_MAGIC);
    get_digest(image_path, d);
    mutate_on_read = 1;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_STALE, yan_image_assets_read(image_path, "race.png", d, NULL, &rd));
    TEST_ASSERT_EQUAL_INT(0, mutate_on_read);
    TEST_ASSERT_NULL(rd.data);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_four_formats_permissions_list_and_read);
    RUN_TEST(test_preflight_traversal_dependency_and_list_empty);
    RUN_TEST(test_magic_and_size_bounds);
    RUN_TEST(test_symlinks_and_fifos);
    RUN_TEST(test_idempotent_repair_corrupt_exists_and_priority);
    RUN_TEST(test_large_index_1024_limit_directory_full_and_cancel);
    return UNITY_END();
}
