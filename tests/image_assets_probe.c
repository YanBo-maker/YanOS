#define _XOPEN_SOURCE 700
#include "image_assets.h"
#include "note_write.h"
#include "semantic_posix.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void print_hex(const uint8_t d[32])
{
    static const char hex[] = "0123456789abcdef";
    for (unsigned i = 0; i < 32u; ++i) {
        putchar(hex[d[i] >> 4]);
        putchar(hex[d[i] & 15u]);
    }
    putchar('\n');
}

static bool parse_hex(const char *s, uint8_t out[32])
{
    if (strlen(s) != 64u) return false;
    for (unsigned i = 0; i < 32u; ++i) {
        unsigned v = 0;
        for (unsigned k = 0; k < 2u; ++k) {
            char c = s[2u * i + k];
            unsigned nib = (c >= '0' && c <= '9') ? (unsigned)(c - '0')
                         : (c >= 'a' && c <= 'f') ? (unsigned)(c - 'a' + 10) : 16u;
            if (nib >= 16u) return false;
            v = (v << 4) | nib;
        }
        out[i] = (uint8_t)v;
    }
    return true;
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    if (!strcmp(argv[1], "digest") && argc == 3) {
        YanSemanticPosix a = {0};
        a.image_fd = a.index_fd = -1;
        if (yan_semantic_posix_open_image_ex(&a, argv[2]) != YAN_IMAGE_OPEN_OK) return 1;
        YanSemanticSource s;
        uint8_t d[32];
        yan_semantic_posix_bind_source(&a, &s);
        YanSemanticResult r = yan_semantic_source_digest(&s, d);
        (void)yan_semantic_posix_cleanup(&a);
        if (r != YAN_SEMANTIC_OK) return 1;
        print_hex(d);
        return 0;
    }
    if (!strcmp(argv[1], "import") && argc == 7) {
        YanImageImportOptions o = {0};
        o.image = argv[2];
        o.import_dir = argv[3];
        o.source_name = argv[4];
        o.name = argv[5];
        if (!strcmp(argv[6], "dry")) {
            o.dry_run = true;
        } else {
            if (!parse_hex(argv[6], o.expected_source)) return 2;
            o.has_expected_source = true;
        }
        YanImageImportResult res = {0};
        YanImageAssetResult r = yan_image_assets_import(&o, &res);
        if (r != YAN_IMAGE_ASSET_OK) {
            printf("%s\n", yan_image_asset_result_name(r));
            return 3;
        }
        print_hex(res.source_sha256);
        yan_image_assets_import_free(&res);
        return 0;
    }
    if (!strcmp(argv[1], "read") && argc == 5) {
        YanImageAssetRead res = {0};
        YanImageAssetResult r = yan_image_assets_read(argv[2], argv[3], NULL, NULL, &res);
        if (r != YAN_IMAGE_ASSET_OK) {
            printf("%s\n", yan_image_asset_result_name(r));
            return 3;
        }
        int fd = open(argv[4], O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
        if (fd < 0) { yan_image_assets_read_free(&res); return 1; }
        uint32_t off = 0;
        while (off < res.bytes) {
            ssize_t n = write(fd, res.data + off, res.bytes - off);
            if (n <= 0) { (void)close(fd); yan_image_assets_read_free(&res); return 1; }
            off += (uint32_t)n;
        }
        (void)close(fd);
        printf("%s %u %s\n", res.mime_type, res.bytes, res.sha256);
        yan_image_assets_read_free(&res);
        return 0;
    }
    if (!strcmp(argv[1], "write-note") && argc == 5) {
        bool committed = false;
        size_t len = strlen(argv[4]);
        YanFsResult r = yan_note_write(argv[2], false, argv[3], (const uint8_t *)argv[4], (uint32_t)len, &committed);
        return r == YAN_FS_OK && committed ? 0 : 1;
    }
    return 2;
}
