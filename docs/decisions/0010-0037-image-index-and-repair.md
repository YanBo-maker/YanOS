# 0010：0037 笔记图片清单的既有可见性与缺失旁置文件同哈希补回

- **日期**：2026-12-25　**状态**：Accepted（闫博 2026-12-25 裁定）　**决策人**：闫博
- **关联**：[0003 目录容量与图片方案](0003-file-limit-and-images.md)、[0035 Agent 可写知识工具](../specs/0035-agent-writable-knowledge.md)、[0037 笔记图片规格](../specs/0037-note-images.md)

## 问题

在锁定 [0037](../specs/0037-note-images.md) 前，有两处与既有模块及运维恢复相关的边界需要裁定：

1. `img.index` 存放在 YanFS 根目录以纳入 `source_sha256` 库身份。既有全库扫描（`0025` `grep`、`0026` `search`、`0027`/`0041` 无标签 `meta list`、`0029` `semantic_corpus`、`0028`/`0032`/`0044`）与写工具（`0035` `yanos_note_create` / `yanos_note_replace`、Guest `edit`/`write`/`rm`）是否需要对 `img.index` 新增硬编码豁免或写保护？
2. 当 `NAME` 已在 `img.index` 中登记，但镜像旁置文件 `<realpath(image)>.assets/img/<NAME>` 意外丢失（`ENOENT`）时，用原始图片再次调用导入工具应一律按名称冲突拒绝（`EXISTS`），还是允许在字节数与 SHA-256 与清单记录完全一致时安全补回旁置文件？

## 裁定（闫博 2026-12-25）

1. **`img.index` 保持零特判**：不修改 `0025`–`0045` 任何已锁定代码或验收契约。`img.index` 作为普通无头 YanFS 文本文件占用 1 个目录槽（容量 `N` 的镜像剩余最多 `N - 1` 个普通笔记槽），在既有无标签列表、文本检索和语义语料分段中按普通无头文本处理；若被手工改坏，由 `0037` 图片命令和图片 MCP 工具精确报告 `IMAGE_INDEX`。
2. **允许同哈希安全补回缺失旁置文件**：当 `NAME` 已在 `img.index` 登记且导入文件的 `(BYTES, SHA256)` 与已登记项逐位一致时：
   - 若 `.assets/img/<NAME>` 存在且常规文件校验一致，按幂等 `unchanged: true` 返回（零写盘）；
   - 若 `.assets/img/<NAME>` 缺失（`ENOENT`），允许在携带匹配 `expected_source` 的提交流程中于 `LOCK_EX` 下原子补回该旁置文件（`img.index` 与 `source_sha256` 保持不变，响应标记 `repaired_asset: true`）；
   - 若 `.assets/img/<NAME>` 存在但字节/大小损坏或类型非法，明确报 `ASSET_CORRUPT`（或 `IO`），绝不静默覆盖篡改现场；若导入文件与已登记 `(BYTES, SHA256)` 不同，仍报 `EXISTS`。
