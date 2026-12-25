#define _XOPEN_SOURCE 700
#include "image_assets.h"
#include "note_write.h"
#include "semantic_posix.h"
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
static char asset_path[768];
static char assets_dir[512];

static const uint8_t PNG_DATA[] = {0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,'A','B','C','D'};

static int fail_write_mode;   /* 1=step1 EIO, 2=step1 ENOSPC, 3=step2 copy EIO */
static int fail_pwrite;
static int fail_reg_fsync;    /* 1=next reg fsync (step1), 2=second reg fsync (step2) */
static int fail_dir_fsync;    /* 1=next dir fsync (step1), 2=post-rename dir fsync */
static int fail_rename;       /* 1=EIO, 2=swap asset to bystander then EIO */
static int fail_renameat;
static int reg_fsync_seen;
static int dir_fsync_seen;
static bool post_rename_armed;

ssize_t __real_write(int fd, const void *buf, size_t len);
ssize_t __wrap_write(int fd, const void *buf, size_t len)
{
    if (fail_write_mode == 1 && len == sizeof PNG_DATA) { fail_write_mode = 0; errno = EIO; return -1; }
    if (fail_write_mode == 2 && len == sizeof PNG_DATA) { fail_write_mode = 0; errno = ENOSPC; return -1; }
    if (fail_write_mode == 3 && len == YAN_FS_BLOCK_SIZE) { fail_write_mode = 0; errno = EIO; return -1; }
    return __real_write(fd, buf, len);
}

ssize_t __real_pwrite(int fd, const void *buf, size_t len, off_t off);
ssize_t __wrap_pwrite(int fd, const void *buf, size_t len, off_t off)
{
    if (fail_pwrite) { fail_pwrite = 0; errno = EIO; return -1; }
    return __real_pwrite(fd, buf, len, off);
}

int __real_fsync(int fd);
int __wrap_fsync(int fd)
{
    struct stat st;
    if (fstat(fd, &st) == 0) {
        if (S_ISREG(st.st_mode) && fail_reg_fsync) {
            ++reg_fsync_seen;
            if (reg_fsync_seen == fail_reg_fsync) { fail_reg_fsync = 0; errno = EIO; return -1; }
        }
        if (S_ISDIR(st.st_mode) && fail_dir_fsync) {
            if (fail_dir_fsync == 1) { fail_dir_fsync = 0; errno = EIO; return -1; }
            if (fail_dir_fsync == 2 && post_rename_armed) {
                fail_dir_fsync = 0; post_rename_armed = false; errno = EIO; return -1;
            }
            ++dir_fsync_seen;
        }
    }
    return __real_fsync(fd);
}

int __real_rename(const char *from, const char *to);
int __wrap_rename(const char *from, const char *to)
{
    if (fail_rename == 1) { fail_rename = 0; errno = EIO; return -1; }
    if (fail_rename == 2) {
        fail_rename = 0;
        char alt[512];
        snprintf(alt, sizeof alt, "%s/bystander", tmp_root);
        int fd = open(alt, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
        if (fd >= 0) { (void)__real_write(fd, "KEEP", 4u); (void)close(fd); }
        (void)__real_rename(alt, asset_path);
        errno = EIO;
        return -1;
    }
    if (fail_dir_fsync == 2) post_rename_armed = true;
    return __real_rename(from, to);
}

int __real_renameat(int oldfd, const char *oldp, int newfd, const char *newp);
int __wrap_renameat(int oldfd, const char *oldp, int newfd, const char *newp)
{
    if (fail_renameat) { fail_renameat = 0; errno = EIO; return -1; }
    return __real_renameat(oldfd, oldp, newfd, newp);
}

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

static void write_file(const char *path, const uint8_t *data, size_t len)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(0, fd);
    size_t off = 0;
    while (off < len) {
        ssize_t n = __real_write(fd, data + off, len - off);
        TEST_ASSERT_GREATER_THAN_INT(0, n);
        off += (size_t)n;
    }
    TEST_ASSERT_EQUAL_INT(0, close(fd));
}

static uint8_t *slurp(const char *path, size_t *len_out)
{
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(0, fd);
    struct stat st;
    TEST_ASSERT_EQUAL_INT(0, fstat(fd, &st));
    *len_out = (size_t)st.st_size;
    uint8_t *buf = malloc(*len_out);
    TEST_ASSERT_NOT_NULL(buf);
    size_t off = 0;
    while (off < *len_out) {
        ssize_t n = read(fd, buf + off, *len_out - off);
        TEST_ASSERT_GREATER_THAN_INT(0, n);
        off += (size_t)n;
    }
    TEST_ASSERT_EQUAL_INT(0, close(fd));
    return buf;
}

static void digest_of(const char *path, uint8_t out[32])
{
    YanSemanticPosix a = {0};
    a.image_fd = a.index_fd = -1;
    TEST_ASSERT_EQUAL(YAN_IMAGE_OPEN_OK, yan_semantic_posix_open_image_ex(&a, path));
    YanSemanticSource src;
    yan_semantic_posix_bind_source(&a, &src);
    TEST_ASSERT_EQUAL(YAN_SEMANTIC_OK, yan_semantic_source_digest(&src, out));
    TEST_ASSERT_EQUAL(YAN_SEMANTIC_OK, yan_semantic_posix_cleanup(&a));
}

static YanImageImportOptions opts(const uint8_t d[32])
{
    YanImageImportOptions o = {0};
    o.image = image_path;
    o.import_dir = import_dir;
    o.source_name = "src.bin";
    o.name = "a.png";
    o.has_expected_source = true;
    memcpy(o.expected_source, d, 32u);
    return o;
}

static void assert_unchanged(const uint8_t *before, size_t before_len, const uint8_t d_before[32])
{
    size_t after_len = 0;
    uint8_t *after = slurp(image_path, &after_len), d_after[32];
    TEST_ASSERT_EQUAL_UINT(before_len, after_len);
    TEST_ASSERT_EQUAL_MEMORY(before, after, before_len);
    free(after);
    digest_of(image_path, d_after);
    TEST_ASSERT_EQUAL_MEMORY(d_before, d_after, 32u);
}

void setUp(void)
{
    fail_write_mode = fail_pwrite = fail_reg_fsync = fail_dir_fsync = 0;
    fail_rename = fail_renameat = reg_fsync_seen = dir_fsync_seen = 0;
    post_rename_armed = false;
    snprintf(tmp_root, sizeof tmp_root, "/tmp/yan-img-faults-XXXXXX");
    TEST_ASSERT_NOT_NULL(mkdtemp(tmp_root));
    snprintf(image_path, sizeof image_path, "%s/notes.img", tmp_root);
    snprintf(import_dir, sizeof import_dir, "%s/import", tmp_root);
    snprintf(assets_dir, sizeof assets_dir, "%s.assets", image_path);
    snprintf(asset_path, sizeof asset_path, "%s/img/a.png", assets_dir);
    TEST_ASSERT_EQUAL_INT(0, mkdir(import_dir, 0700));
    uint8_t *img = calloc(16u, YAN_FS_BLOCK_SIZE);
    TEST_ASSERT_NOT_NULL(img);
    TEST_ASSERT_EQUAL(YAN_FS_OK, yan_fs_format_metadata(img, 16u));
    write_file(image_path, img, 16u * YAN_FS_BLOCK_SIZE);
    free(img);
    char src[512];
    snprintf(src, sizeof src, "%s/src.bin", import_dir);
    write_file(src, PNG_DATA, sizeof PNG_DATA);
}

void tearDown(void)
{
    remove_tree(tmp_root);
}

static void test_step1_faults_clean_rollback(void)
{
    size_t blen = 0;
    uint8_t *before = slurp(image_path, &blen), d[32];
    digest_of(image_path, d);
    YanImageImportOptions o = opts(d);
    YanImageImportResult r = {0};

    fail_write_mode = 1;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets_dir, F_OK));

    fail_write_mode = 2;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_NOSPACE, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets_dir, F_OK));

    fail_reg_fsync = 1;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets_dir, F_OK));

    fail_renameat = 1;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets_dir, F_OK));

    fail_dir_fsync = 1;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets_dir, F_OK));

    assert_unchanged(before, blen, d);
    free(before);
}

static void test_step2_faults_exact_rollback_and_post_rename_committed(void)
{
    size_t blen = 0;
    uint8_t *before = slurp(image_path, &blen), d[32];
    digest_of(image_path, d);
    YanImageImportOptions o = opts(d);
    YanImageImportResult r = {0};

    fail_write_mode = 3;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets_dir, F_OK));

    fail_pwrite = 1;
    TEST_ASSERT_NOT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets_dir, F_OK));

    reg_fsync_seen = 0;
    fail_reg_fsync = 2;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets_dir, F_OK));

    fail_rename = 1;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    TEST_ASSERT_EQUAL_INT(-1, access(assets_dir, F_OK));
    assert_unchanged(before, blen, d);

    /* If <name> is replaced by a bystander inode before rollback, keep bystander and return IO. */
    fail_rename = 2;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_FALSE(r.committed);
    size_t alt_len = 0;
    uint8_t *alt = slurp(asset_path, &alt_len);
    TEST_ASSERT_EQUAL_UINT(4u, alt_len);
    TEST_ASSERT_EQUAL_MEMORY("KEEP", alt, 4u);
    free(alt);
    assert_unchanged(before, blen, d);
    remove_tree(assets_dir);

    /* Post-rename parent directory fsync failure reports committed == true and leaves readable asset. */
    fail_dir_fsync = 2;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_TRUE(r.committed);
    YanImageAssetRead rd = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));
    TEST_ASSERT_EQUAL_MEMORY(PNG_DATA, rd.data, sizeof PNG_DATA);
    yan_image_assets_read_free(&rd);
    free(before);
}

static void test_repair_dir_fsync_committed_and_orphan_overwrite(void)
{
    uint8_t d[32];
    digest_of(image_path, d);
    YanImageImportOptions o = opts(d);
    YanImageImportResult r = {0};
    char imgdir[768];
    snprintf(imgdir, sizeof imgdir, "%s/img", assets_dir);

    /* Pre-existing unregistered orphan file is safely overwritten on import retry. */
    TEST_ASSERT_EQUAL_INT(0, mkdir(assets_dir, 0700));
    TEST_ASSERT_EQUAL_INT(0, mkdir(imgdir, 0700));
    write_file(asset_path, (const uint8_t *)"ORPHAN", 6u);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_import(&o, &r));
    TEST_ASSERT_TRUE(r.committed);
    yan_image_assets_import_free(&r);
    YanImageAssetRead rd = {0};
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));
    TEST_ASSERT_EQUAL_MEMORY(PNG_DATA, rd.data, sizeof PNG_DATA);
    yan_image_assets_read_free(&rd);

    /* Delete sidecar and fail directory fsync during same-hash repair -> committed == true. */
    TEST_ASSERT_EQUAL_INT(0, unlink(asset_path));
    digest_of(image_path, d);
    o = opts(d);
    fail_dir_fsync = 1;
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_IO, yan_image_assets_import(&o, &r));
    TEST_ASSERT_TRUE(r.committed);
    TEST_ASSERT_EQUAL(YAN_IMAGE_ASSET_OK, yan_image_assets_read(image_path, "a.png", NULL, NULL, &rd));
    TEST_ASSERT_EQUAL_MEMORY(PNG_DATA, rd.data, sizeof PNG_DATA);
    yan_image_assets_read_free(&rd);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_step1_faults_clean_rollback);
    RUN_TEST(test_step2_faults_exact_rollback_and_post_rename_committed);
    RUN_TEST(test_repair_dir_fsync_committed_and_orphan_overwrite);
    return UNITY_END();
}
