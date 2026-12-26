#ifndef YAN_TOOLS_MCP_TERM_SEARCH_H
#define YAN_TOOLS_MCP_TERM_SEARCH_H
#include "note_metadata_format.h"
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define YAN_MCP_TERM_SEARCH_OUTPUT_MAX 1048576u
typedef enum {
    YAN_MCP_TERM_SEARCH_OK = 0, YAN_MCP_TERM_SEARCH_INVALID, YAN_MCP_TERM_SEARCH_BUSY,
    YAN_MCP_TERM_SEARCH_STALE, YAN_MCP_TERM_SEARCH_NOT_FOUND, YAN_MCP_TERM_SEARCH_METADATA,
    YAN_MCP_TERM_SEARCH_CORRUPT, YAN_MCP_TERM_SEARCH_UNSUPPORTED, YAN_MCP_TERM_SEARCH_LIMIT,
    YAN_MCP_TERM_SEARCH_IO
} YanMcpTermSearchResult;

const char *yan_mcp_term_search_tool_json(void);
const char *yan_mcp_term_search_result_name(YanMcpTermSearchResult result);
bool yan_mcp_term_search_parse(const uint8_t *query, uint32_t query_len,
    const uint8_t (*tags)[64], const uint16_t *tag_lens, uint32_t tag_count,
    YanNoteTagFilter *out_filter, uint8_t out_keywords[1024], uint32_t *out_keyword_len);
YanMcpTermSearchResult yan_mcp_term_search_execute(const char *image,
    const uint8_t *query, uint32_t query_len, const uint8_t (*tags)[64],
    const uint16_t *tag_lens, uint32_t tag_count, const uint8_t *expected_source,
    const volatile sig_atomic_t *cancel, char **payload, size_t *length);
#endif
