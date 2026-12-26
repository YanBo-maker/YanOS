#ifndef YAN_TOOLS_MCP_IMAGE_H
#define YAN_TOOLS_MCP_IMAGE_H
#include "image_assets.h"
#include "mcp_protocol.h"
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

const char *yan_mcp_image_list_tool_json(void);
const char *yan_mcp_image_read_tool_json(void);
const char *yan_mcp_image_import_tool_json(void);
YanImageAssetResult yan_mcp_image_list_execute(const char *image, uint32_t offset,
    const uint8_t *expected, const volatile sig_atomic_t *cancel, char **payload, size_t *length);
YanImageAssetResult yan_mcp_image_read_execute(const char *image, const char *name,
    const uint8_t *expected, const volatile sig_atomic_t *cancel, char **payload, size_t *length);
YanImageAssetResult yan_mcp_image_import_execute(const char *image, const char *import_dir,
    const YanMcpRequest *request, char **payload, size_t *length, bool *committed);
#endif
