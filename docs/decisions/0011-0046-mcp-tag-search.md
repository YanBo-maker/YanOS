# 0011 0046 词项检索与 `tag:` 过滤的 MCP 只读接入裁定

- **状态**：闫博 2026-12-26 裁定
- **日期**：2026-12-26
- **关联**：[0026](../specs/0026-term-search-index.md)、[0027](../specs/0027-note-metadata.md)、[0031](../specs/0031-mcp-retrieval-tools.md)、[0033](../specs/0033-block-mcp-navigation.md)、[0041](../specs/0041-note-meta-mcp-tool.md)、[0046](../specs/0046-mcp-term-tag-search.md)、[0005 决策](0005-note-meta-mcp-tool.md)

## 问题

[0005 决策](0005-note-meta-mcp-tool.md) 与 Issue #111 将 [0027](../specs/0027-note-metadata.md) 标签筛选缺失的 MCP 用户面拆为两项：文件名单级 `meta list` AND 筛选（`0027:83`，已由 [0041-R2](../specs/0041-note-meta-mcp-tool.md) `yanos_note_list` 交付）与行检索级 `search` 的 `tag:` 操作符（`0027:97–106`）。目前 MCP 仅提供依赖向量索引与 `llama-server` 推理进程的 `yanos_search`（[0031](../specs/0031-mcp-retrieval-tools.md)，无标签过滤），缺少无需推理进程、与 Guest `search [tag:TAG ...] TERMS...` 同源的确定性词项与标签交集检索工具。

## 裁定

1. **复用 `0026`/`0027` 统一词项与标签筛选引擎，新增独立只读工具 `yanos_term_search`**：直接基于只读挂载的 YanFS（最高 4095 文件）流式驱动 `os/search_terms.*` 与 `os/search_terms_linear.*`（`yan_search_terms` / `yan_search_terms_filtered`），仅读取 `--disk-image`，不访问 `--index`、`--model`、`--runner`，不启动 `llama-server`。不改写既有 `yanos_search`（`0031`）。
2. **新增正交无值开关 `--allow-term-search`，保持 `serverInfo.version == "0035"`**：未传 `--allow-term-search` 时，既有全部 16 种开关组合的 `tools/list` 原始字节逐字节不变，调用 `yanos_term_search` 返回 JSON-RPC `-32602`；开启后在所有已启用既有工具之后追加 `yanos_term_search`。
3. **同时接受结构化 `tags` 数组与未加外双引号 `query` 内的 `tag:TAG` 操作符**：
   - 输入参数为 `{ "query": string, "tags"?: string[], "expected_source"?: string }`；
   - 未加整条外双引号的 `query` 按 `0027:99` 识别大小写精确的独立 `tag:TAG` token，与可选 `tags` 数组按首次出现顺序合并并精确去重（去重后最多 16 个不同合法标签）；整条外双引号包裹的 `query` 按 `0027:101` 不解析内部 `tag:` 操作符（仍可配合结构化 `tags` 数组）；
   - 剥离 `tag:` token 后须至少保留 1 个合法的 `0026` 关键词组（canonical 去重后 `1..16` 组），纯标签无关键词（tag-only）零 I/O 返回 `INVALID`。
