#include "mcp_image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *buf; size_t len, cap; bool bad; } Comp;
static void add(Comp *c, const char *s)
{
    size_t n = strlen(s);
    if (c->bad || n > c->cap - c->len) { c->bad = true; return; }
    memcpy(c->buf + c->len, s, n); c->len += n; c->buf[c->len] = '\0';
}
static const char hash_p[] = "\"expected_source\":{\"type\":\"string\",\"pattern\":\"^[0-9a-f]{64}$\"}",
    sha_p[] = "\"source_sha256\":{\"type\":\"string\",\"pattern\":\"^[0-9a-f]{64}$\"}",
    prev_p[] = "\"previous_source_sha256\":{\"type\":\"string\",\"pattern\":\"^[0-9a-f]{64}$\"}",
    img_sha_p[] = "\"sha256\":{\"type\":\"string\",\"pattern\":\"^[0-9a-f]{64}$\"}",
    mime_p[] = "\"mime_type\":{\"enum\":[\"image/png\",\"image/jpeg\",\"image/webp\",\"image/gif\"]}",
    bytes_p[] = "\"bytes\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":1048576}",
    name_p[] = "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":31}",
    sname_p[] = "\"source_name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":31}",
    ro_ann[] = "\"annotations\":{\"readOnlyHint\":true,\"destructiveHint\":false,\"idempotentHint\":true,\"openWorldHint\":false}",
    rw_ann[] = "\"annotations\":{\"readOnlyHint\":false,\"destructiveHint\":false,\"idempotentHint\":true,\"openWorldHint\":false}";

const char *yan_mcp_image_list_tool_json(void)
{
    static char buf[2048]; static bool ready;
    if (ready) return buf;
    Comp c = {buf, 0, sizeof buf - 1, false}; buf[0] = '\0';
    add(&c, "{\"name\":\"yanos_image_list\",\"description\":\"Read-only list of registered images in img.index ASCII order, up to 20 per page. offset > 0 requires expected_source.\",\"inputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1024},");
    add(&c, hash_p);
    add(&c, "}},\"outputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"schema_version\",\"operation\",\"source_sha256\",\"total\",\"offset\",\"shown\",\"complete\",\"next_offset\",\"images\"],\"properties\":{\"schema_version\":{\"const\":1},\"operation\":{\"const\":\"image_list\"},");
    add(&c, sha_p);
    add(&c, ",\"total\":{\"type\":\"integer\",\"minimum\":0},\"offset\":{\"type\":\"integer\",\"minimum\":0},\"shown\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":20},\"complete\":{\"type\":\"boolean\"},\"next_offset\":{\"type\":[\"integer\",\"null\"],\"minimum\":0},\"images\":{\"type\":\"array\",\"maxItems\":20,\"items\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"name\",\"bytes\",\"sha256\",\"mime_type\"],\"properties\":{");
    add(&c, name_p); add(&c, ","); add(&c, bytes_p); add(&c, ","); add(&c, img_sha_p); add(&c, ","); add(&c, mime_p);
    add(&c, "}}}}},"); add(&c, ro_ann); add(&c, "}");
    if (c.bad) return NULL;
    return (ready = true), buf;
}
const char *yan_mcp_image_read_tool_json(void)
{
    static char buf[2048]; static bool ready;
    if (ready) return buf;
    Comp c = {buf, 0, sizeof buf - 1, false}; buf[0] = '\0';
    add(&c, "{\"name\":\"yanos_image_read\",\"description\":\"Read-only verified fetch of one registered image from .assets/img/. Validates size, magic bytes and SHA-256 against img.index before returning MCP image content.\",\"inputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"name\"],\"properties\":{");
    add(&c, name_p); add(&c, ","); add(&c, hash_p);
    add(&c, "}},\"outputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"schema_version\",\"operation\",\"source_sha256\",\"name\",\"bytes\",\"sha256\",\"mime_type\"],\"properties\":{\"schema_version\":{\"const\":1},\"operation\":{\"const\":\"image_read\"},");
    add(&c, sha_p); add(&c, ","); add(&c, name_p); add(&c, ","); add(&c, bytes_p); add(&c, ","); add(&c, img_sha_p); add(&c, ","); add(&c, mime_p);
    add(&c, "}},"); add(&c, ro_ann); add(&c, "}");
    if (c.bad) return NULL;
    return (ready = true), buf;
}
const char *yan_mcp_image_import_tool_json(void)
{
    static char buf[4096]; static bool ready;
    if (ready) return buf;
    Comp c = {buf, 0, sizeof buf - 1, false}; buf[0] = '\0';
    add(&c, "{\"name\":\"yanos_image_import\",\"description\":\"Import one raster image (.png/.jpg/.jpeg/.webp/.gif, 1..1048576 bytes) from startup --image-import-dir into .assets/img/ and register it in img.index. Always run dry_run: true first, show the preview text, line diff, bytes and sha256 to Yan Bo, and confirm in the same session before committing with expected_source set to source_sha256. Repairs a missing sidecar with matching hash (repaired_asset: true).\",\"inputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"source_name\",\"name\"],\"properties\":{");
    add(&c, sname_p); add(&c, ","); add(&c, name_p); add(&c, ",\"dry_run\":{\"type\":\"boolean\"},"); add(&c, hash_p);
    add(&c, "}},\"outputSchema\":{\"type\":\"object\",\"oneOf\":[{\"additionalProperties\":false,\"required\":[\"schema_version\",\"operation\",\"source_name\",\"name\",\"bytes\",\"sha256\",\"mime_type\",\"source_sha256\",\"previous_source_sha256\"],\"properties\":{\"schema_version\":{\"const\":1},\"operation\":{\"const\":\"image_import\"},");
    add(&c, sname_p); add(&c, ","); add(&c, name_p); add(&c, ","); add(&c, bytes_p); add(&c, ","); add(&c, img_sha_p); add(&c, ","); add(&c, mime_p); add(&c, ","); add(&c, sha_p); add(&c, ","); add(&c, prev_p);
    add(&c, ",\"unchanged\":{\"type\":\"boolean\"},\"repaired_asset\":{\"type\":\"boolean\"}}},{\"additionalProperties\":false,\"required\":[\"schema_version\",\"operation\",\"source_name\",\"name\",\"bytes\",\"sha256\",\"mime_type\",\"source_sha256\",\"text\",\"diff\"],\"properties\":{\"schema_version\":{\"const\":1},\"operation\":{\"const\":\"image_import_preview\"},");
    add(&c, sname_p); add(&c, ","); add(&c, name_p); add(&c, ","); add(&c, bytes_p); add(&c, ","); add(&c, img_sha_p); add(&c, ","); add(&c, mime_p); add(&c, ","); add(&c, sha_p);
    add(&c, ",\"text\":{\"type\":\"string\"},\"diff\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"start_line\",\"removed\",\"added\"],\"properties\":{\"start_line\":{\"type\":\"integer\",\"minimum\":0},\"removed\":{\"type\":\"array\",\"items\":{\"type\":\"string\"}},\"added\":{\"type\":\"array\",\"items\":{\"type\":\"string\"}}}},\"unchanged\":{\"type\":\"boolean\"},\"repaired_asset\":{\"type\":\"boolean\"}}}]},");
    add(&c, rw_ann); add(&c, "}");
    if (c.bad) return NULL;
    return (ready = true), buf;
}
static bool add_sha(yyjson_mut_doc *doc, yyjson_mut_val *obj, const char *key, const uint8_t d[32])
{
    static const char hex[] = "0123456789abcdef"; char s[65];
    for (unsigned i = 0; i < 32u; ++i) { s[2u * i] = hex[d[i] >> 4]; s[2u * i + 1u] = hex[d[i] & 15u]; }
    s[64] = '\0'; return yyjson_mut_obj_add_strcpy(doc, obj, key, s);
}
typedef struct { const uint8_t *text; uint32_t len; } Line;
static uint32_t line_count(const uint8_t *t, uint32_t len)
{
    uint32_t n = 0; for (uint32_t i = 0; i < len; ++i) if (t[i] == '\n') ++n;
    return len && t[len - 1u] != '\n' ? n + 1u : n;
}
static void split_lines(const uint8_t *t, uint32_t len, Line *out)
{
    uint32_t n = 0, st = 0;
    for (uint32_t i = 0; i < len; ++i) if (t[i] == '\n') { out[n++] = (Line){t + st, i - st + 1u}; st = i + 1u; }
    if (st < len) out[n] = (Line){t + st, len - st};
}
static bool same_line(Line a, Line b) { return a.len == b.len && (!a.len || !memcmp(a.text, b.text, a.len)); }
static bool add_diff(yyjson_mut_doc *doc, yyjson_mut_val *root, const uint8_t *ot, uint32_t ol, const uint8_t *nt, uint32_t nl)
{
    uint32_t oc = line_count(ot, ol), nc = line_count(nt, nl), pre = 0, suf = 0, sh = oc < nc ? oc : nc;
    Line *old = oc ? malloc(oc * sizeof *old) : NULL, *nw = nc ? malloc(nc * sizeof *nw) : NULL;
    if ((oc && !old) || (nc && !nw)) { free(old); free(nw); return false; }
    split_lines(ot, ol, old); split_lines(nt, nl, nw);
    while (pre < sh && same_line(old[pre], nw[pre])) ++pre;
    while (suf < sh - pre && same_line(old[oc - 1u - suf], nw[nc - 1u - suf])) ++suf;
    uint32_t rem = oc - pre - suf, addn = nc - pre - suf;
    yyjson_mut_val *d = yyjson_mut_obj(doc), *ra = yyjson_mut_arr(doc), *aa = yyjson_mut_arr(doc);
    bool ok = d && ra && aa && yyjson_mut_obj_add_uint(doc, d, "start_line", rem || addn ? pre + 1u : 0u);
    for (uint32_t i = 0; ok && i < rem; ++i) ok = yyjson_mut_arr_add_strncpy(doc, ra, (const char *)old[pre + i].text, old[pre + i].len);
    for (uint32_t i = 0; ok && i < addn; ++i) ok = yyjson_mut_arr_add_strncpy(doc, aa, (const char *)nw[pre + i].text, nw[pre + i].len);
    ok = ok && yyjson_mut_obj_add_val(doc, d, "removed", ra) && yyjson_mut_obj_add_val(doc, d, "added", aa) && yyjson_mut_obj_add_val(doc, root, "diff", d);
    free(old); free(nw); return ok;
}
YanImageAssetResult yan_mcp_image_list_execute(const char *image, uint32_t offset,
    const uint8_t *expected, const volatile sig_atomic_t *cancel, char **payload, size_t *length)
{
    if (!payload || !length) return YAN_IMAGE_ASSET_INVALID;
    *payload = NULL; *length = 0;
    YanImageAssetList list;
    YanImageAssetResult r = yan_image_assets_list(image, offset, expected, cancel, &list);
    if (r != YAN_IMAGE_ASSET_OK) return r;
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    yyjson_mut_val *root = doc ? yyjson_mut_obj(doc) : NULL, *arr = root ? yyjson_mut_arr(doc) : NULL;
    if (doc) yyjson_mut_doc_set_root(doc, root);
    bool ok = root && arr && yyjson_mut_obj_add_uint(doc, root, "schema_version", 1) &&
        yyjson_mut_obj_add_str(doc, root, "operation", "image_list") &&
        add_sha(doc, root, "source_sha256", list.source_sha256) &&
        yyjson_mut_obj_add_uint(doc, root, "total", list.total) &&
        yyjson_mut_obj_add_uint(doc, root, "offset", list.offset) &&
        yyjson_mut_obj_add_uint(doc, root, "shown", list.shown) &&
        yyjson_mut_obj_add_bool(doc, root, "complete", list.complete) &&
        (list.complete ? yyjson_mut_obj_add_null(doc, root, "next_offset")
                       : yyjson_mut_obj_add_uint(doc, root, "next_offset", list.next_offset));
    for (uint32_t i = 0; ok && i < list.shown; ++i) {
        yyjson_mut_val *it = yyjson_mut_obj(doc);
        ok = it && yyjson_mut_obj_add_strcpy(doc, it, "name", list.images[i].name) &&
            yyjson_mut_obj_add_uint(doc, it, "bytes", list.images[i].bytes) &&
            yyjson_mut_obj_add_strcpy(doc, it, "sha256", list.images[i].sha256) &&
            yyjson_mut_obj_add_str(doc, it, "mime_type", list.images[i].mime_type) &&
            yyjson_mut_arr_add_val(arr, it);
    }
    if (ok && yyjson_mut_obj_add_val(doc, root, "images", arr))
        *payload = yyjson_mut_write_opts(doc, 0, NULL, length, NULL);
    yyjson_mut_doc_free(doc);
    return *payload ? YAN_IMAGE_ASSET_OK : YAN_IMAGE_ASSET_IO;
}
YanImageAssetResult yan_mcp_image_read_execute(const char *image, const char *name,
    const uint8_t *expected, const volatile sig_atomic_t *cancel, char **payload, size_t *length)
{
    if (!payload || !length) return YAN_IMAGE_ASSET_INVALID;
    *payload = NULL; *length = 0;
    YanImageAssetRead rd;
    YanImageAssetResult r = yan_image_assets_read(image, name, expected, cancel, &rd);
    if (r != YAN_IMAGE_ASSET_OK) return r;
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    yyjson_mut_val *root = doc ? yyjson_mut_obj(doc) : NULL;
    if (doc) yyjson_mut_doc_set_root(doc, root);
    size_t meta_len = 0; char *meta = NULL;
    bool ok = root && yyjson_mut_obj_add_uint(doc, root, "schema_version", 1) &&
        yyjson_mut_obj_add_str(doc, root, "operation", "image_read") &&
        add_sha(doc, root, "source_sha256", rd.source_sha256) &&
        yyjson_mut_obj_add_strcpy(doc, root, "name", rd.name) &&
        yyjson_mut_obj_add_uint(doc, root, "bytes", rd.bytes) &&
        yyjson_mut_obj_add_strcpy(doc, root, "sha256", rd.sha256) &&
        yyjson_mut_obj_add_str(doc, root, "mime_type", rd.mime_type);
    if (ok) meta = yyjson_mut_write_opts(doc, 0, NULL, &meta_len, NULL);
    yyjson_mut_doc_free(doc);
    if (!meta || !rd.data || !rd.bytes || rd.bytes > YAN_IMAGE_MAX_BYTES || meta_len > YAN_MCP_IMAGE_OUTPUT_MAX - 1u - rd.bytes) {
        free(meta); yan_image_assets_read_free(&rd); return YAN_IMAGE_ASSET_IO;
    }
    char *frame = malloc(meta_len + 1u + rd.bytes);
    if (!frame) { free(meta); yan_image_assets_read_free(&rd); return YAN_IMAGE_ASSET_IO; }
    memcpy(frame, meta, meta_len); frame[meta_len] = '\0';
    memcpy(frame + meta_len + 1u, rd.data, rd.bytes);
    *payload = frame; *length = meta_len + 1u + rd.bytes;
    free(meta); yan_image_assets_read_free(&rd);
    return YAN_IMAGE_ASSET_OK;
}
YanImageAssetResult yan_mcp_image_import_execute(const char *image, const char *import_dir,
    const YanMcpRequest *req, char **payload, size_t *length, bool *committed)
{
    if (!payload || !length) return YAN_IMAGE_ASSET_INVALID;
    *payload = NULL; *length = 0; if (committed) *committed = false;
    if (!req) return YAN_IMAGE_ASSET_INVALID;
    YanImageImportOptions opt = {image, import_dir, req->source_name, req->name,
        req->dry_run, req->has_expected_source, {0}};
    if (req->has_expected_source) memcpy(opt.expected_source, req->expected_source, 32u);
    YanImageImportResult res;
    YanImageAssetResult r = yan_image_assets_import(&opt, &res);
    if (committed) *committed = res.committed;
    if (r != YAN_IMAGE_ASSET_OK) { yan_image_assets_import_free(&res); return r; }
    yyjson_mut_doc *doc = yyjson_mut_doc_new(NULL);
    yyjson_mut_val *root = doc ? yyjson_mut_obj(doc) : NULL;
    if (doc) yyjson_mut_doc_set_root(doc, root);
    bool ok = root && yyjson_mut_obj_add_uint(doc, root, "schema_version", 1) &&
        yyjson_mut_obj_add_str(doc, root, "operation", res.dry_run ? "image_import_preview" : "image_import") &&
        yyjson_mut_obj_add_strcpy(doc, root, "source_name", req->source_name) &&
        yyjson_mut_obj_add_strcpy(doc, root, "name", res.name) &&
        yyjson_mut_obj_add_uint(doc, root, "bytes", res.bytes) &&
        yyjson_mut_obj_add_strcpy(doc, root, "sha256", res.sha256) &&
        yyjson_mut_obj_add_str(doc, root, "mime_type", res.mime_type) &&
        add_sha(doc, root, "source_sha256", res.source_sha256);
    if (ok && !res.dry_run) ok = add_sha(doc, root, "previous_source_sha256", res.previous_source_sha256);
    if (ok && res.dry_run) {
        const char *txt = res.new_index ? (const char *)res.new_index : "";
        ok = yyjson_mut_obj_add_strncpy(doc, root, "text", txt, res.new_index_len) &&
            add_diff(doc, root, res.old_index, res.old_index_len, res.new_index, res.new_index_len);
    }
    if (ok && res.unchanged) ok = yyjson_mut_obj_add_bool(doc, root, "unchanged", true);
    if (ok && res.repaired_asset) ok = yyjson_mut_obj_add_bool(doc, root, "repaired_asset", true);
    if (ok) *payload = yyjson_mut_write_opts(doc, 0, NULL, length, NULL);
    yyjson_mut_doc_free(doc); yan_image_assets_import_free(&res);
    return *payload ? YAN_IMAGE_ASSET_OK : YAN_IMAGE_ASSET_IO;
}
