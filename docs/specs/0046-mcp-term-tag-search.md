# 0046：MCP 词项检索与 `tag:` 标签 AND 过滤工具

- **意图**：把 [0026](0026-term-search-index.md) 同行词项检索与 [0027](0027-note-metadata.md#标签搜索与既有查询的关系) `search` 的 `tag:` AND 标签过滤能力暴露为只读 MCP 工具 `yanos_term_search`（由独立开关 `--allow-term-search` 门控），使 Agent 无需启动 embedding 模型即可在任意 YanFS v1/v2 镜像上按关键词与标签交集定位原文行并核验整库 `source_sha256`。依据：[0005 决策](../decisions/0005-note-meta-mcp-tool.md)、[0011 决策](../decisions/0011-0046-mcp-tag-search.md)。
- **状态**：Implemented
- **supersedes**：无。扩展 [0031](0031-mcp-retrieval-tools.md)/[0033](0033-block-mcp-navigation.md)/[0041](0041-note-meta-mcp-tool.md)/[0037](0037-note-images.md) 的可选只读 MCP 工具面；既有 16 种开关组合的 `tools/list`、`serverInfo.version`（`"0035"`）与所有旧工具逐字节不变。
- **成功标准**（从闫博的角度看）：
  1. Agent 在未建立向量索引或索引已 `STALE` 的镜像（如 `learning.img` 或刚写完的 `notes.img`）上，调用 `yanos_term_search` 传入 `"tag:os tag:riscv 中断"`（或 `query: "中断", tags: ["os", "riscv"]`），拿到的前 20 条命中文件、物理行号、分数、UTF-8 安全摘要及 `total`/`skipped` 与 Guest 终端执行 `search tag:os tag:riscv 中断` 逐项一致。
  2. 只传标签不传关键词（如 `query: "tag:os"`）被零 I/O 拒绝为 `INVALID`；不传任何标签时与 Guest 普通 `search` 完全一致（不解析元数据头）；带标签时若库内任一合格文本文件存在损坏的 `@yan-note` 头，明确返回 `METADATA`，绝不静默漏掉文件或返回半份结果。
  3. 支持可选 `expected_source` 与前后两次 `source_sha256` 一致性校验，Agent 可直接用返回的 `source_sha256` 与 `file` 继续调用 `yanos_block_list` / `yanos_block_read` / `yanos_note_meta` 深读原文。
  4. 不带 `--allow-term-search` 启动 `yan_mcp` 时，既有全部 16 种开关组合的 `tools/list` 原始字节逐字节不变。

## 三栏边界

| 已决定 | 禁止 | 未规定（留给实现者） |
|---|---|---|
| 新增独立只读工具 `yanos_term_search`，由无值开关 `--allow-term-search` 单独门控，追加在所有已启用既有工具之后 | 修改 `yanos_search`（`0031`）或任何既有工具的 Schema、顺序与字节输出；推进 `serverInfo.version`（保持 `"0035"`） | 工具 `description` 的具体措辞 |
| 复用 `os/search_terms.*` 与 `os/search_terms_linear.*`（`yan_search_terms` / `yan_search_terms_filtered`），仅只读打开 `--disk-image`（不拿 `<image>.lock`） | 访问 `--index`、`--model`、`--runner` 或启动推理子进程；改写任何镜像字节 | 内部 worker 适配缓冲组织（须位于堆上，不在小栈分配大结构） |
| 同时接受结构化 `tags?: string[]` 与未加整条外双引号 `query` 内的独立 `tag:TAG` 操作符（合并精确去重后 `0..16` 个标签），且必须至少含 1 个 `0026` 关键词组 | 放行纯标签无关键词（tag-only）查询；在整条外双引号 `query` 内拆解 `tag:` 操作符；带标签时隐藏合格文本文件的坏头 `METADATA` | — |

## INTENTION

`0041-R2` 已为 MCP 补齐文件名单级的 `yanos_note_list`（`meta list [tag:TAG ...]`），但 `0005` 决策与 Issue #111 拆出的另一半——`0027`「标签搜索与既有查询的关系」中的 `search [tag:TAG ...] TERMS...` 行级词项与标签交集检索——一直没有 MCP 用户面。既有 `yanos_search` 依赖外部 embedding 模型与预先构建的 `.index`，在未建立语义索引的双库学习镜像或刚完成受控写入的镜像上无法直接工作，也无法按 `0027` 标签做精确交集过滤。

本规格落实 [0011 决策](../decisions/0011-0046-mcp-tag-search.md)：在不触碰任何既有工具字节基线的前提下，把经过完整独立 oracle 与变异验证的 `os/search_terms` / `os/search_terms_linear` C17 引擎直接封装为 `--allow-term-search` 门控的只读 MCP 工具 `yanos_term_search`，实现与 Guest `search` 完全同源的行级检索与整库 `source_sha256` 身份锚定。

## SPEC

### R1：查询与 `tag:` 联合语法、只读检索服务与错误顺序

1. **纯内存语法与标签合并规则（零 I/O 预检）**：
   - `arguments` 为封闭对象（`additionalProperties: false`）：必填 `query`（字符串，`1..1023` UTF-8 字节，无内嵌 NUL），可选 `tags`（字符串数组，每项 `1..63` 字节合法 `0027` 标签），可选 `expected_source`（64 位小写十六进制 `[0-9a-f]{64}`）。未知字段或类型不符均零 I/O 报 `INVALID`。
   - 先收集结构化 `tags` 数组（若提供）：按出现顺序逐项执行 `yan_note_tag_valid` 并按原字节精确去重，存入最多 `16` 槽的标签表（第 17 个不同标签报 `INVALID`）。
   - 再解析 `query`（对齐 `0026:25`、`0027:99–101` 与 `os/shell.c`）：
     - 跳过前导 ASCII 空格（`0x20`）；若全为空格报 `INVALID`。
     - **外双引号形态**（首非空字节为 `"`）：必须存在配对闭合 `"`、引号内部非空且不含内嵌 `"`，闭合 `"` 之后仅允许尾随 ASCII 空格（`0x20`）；引号内部原字节直接作为关键词表达式，**不**在其中识别 `tag:` 操作符（若同时传入了结构化 `tags` 数组，仍保留该结构化标签过滤）。
     - **裸查询形态**（首非空字节不为 `"`）：按连续 ASCII 空格（`0x20`）切分 token：
       - 长度 `>= 4` 且以大小写精确的 `"tag:"` 开头的 token：后缀 `token[4..]` 须通过 `yan_note_tag_valid`（空后缀或非法标签报 `INVALID`，后缀内含 `"` 等合法非空白字节原样保留），按首次出现顺序并入上述同一去重标签表（去重后总不同标签超 `16` 报 `INVALID`）；
       - 其余 token 为关键词 token：首个关键词 token 不得以 `'-'` 开头，任一关键词 token 不得含 `"`；各关键词 token 以单个 ASCII 空格重新拼接为关键词表达式；若剥离 `tag:` 后无任何关键词 token（tag-only），报 `INVALID`。
   - 最后对提取出的关键词表达式调用纯语法校验 `yan_search_terms_parse`：空组（纯标点/分隔符）、非法 UTF-8、禁止的控制字节、单 ASCII 词超 `255` 字节或 canonical 折叠去重后超 `16` 个不同组，均零 I/O 报 `INVALID`。
2. **固定错误顺序与流式检索执行**：
   - 沿用 `0033`/`0041` 只读优先级（不拿 `<image>.lock`）：
     ① 参数与语法预检（`INVALID`，零 I/O）→ ② 只读打开并挂载镜像（缺失 `NOT_FOUND`，损坏 `CORRUPT`，不支持版本 `UNSUPPORTED`，I/O 错误 `IO`）并计算前身份 `before` → ③ 若提供 `expected_source` 且 `expected_source != before`，立即返回 `STALE`（不进入全库扫描）→ ④ 在受控可取消块读取包装（轮询 `cancel`）上初始化 `YanSearchTermsLinear`（按镜像实际 `entry_capacity` 分配每槽资格标记，最高 `4095` 槽）与 `YanSearchTerms`：当去重标签数为 `0` 时调用 `yan_search_terms`（不解析元数据头），当去重标签数 `> 0` 时调用 `yan_search_terms_filtered`（先整文件 UTF-8/NUL 预检跳过非文本文件计入 `skipped`，再检查全部合格文本文件的头，任一坏头返回 `METADATA` 且零结果发布），同步回调内通过 `yan_search_terms_read_snippet` 拷贝前 20 条原始 UTF-8 摘要字节 → ⑤ 关闭并重开镜像计算后身份 `after`（`before != after` 返回 `STALE`）→ ⑥ 编码紧凑 JSON 返回。
3. **成功输出结构**：
   - `structuredContent` 与 `content[0].text` 为一致的紧凑 JSON（`outputSchema` `additionalProperties: false`）：
     - `schema_version`: `1`
     - `operation`: `"term_search"`
     - `source_sha256`: 64 位小写 hex（`after`）
     - `query`: 调用方传入的原始 `query` 字符串
     - `tags`: 生效的去重标签数组 `string[]`（`0..16` 项，按首次出现顺序）
     - `total`: 命中总行数（非负整数）
     - `shown`: 返回条数（`0..20`）
     - `skipped`: 因非 UTF-8 或含 NUL 跳过的逻辑文件数
     - `results`: 最多 20 项数组，按分数降序、物理目录槽升序、行号升序排列，每项含 `file`（字符串）、`line`（整数 `>= 1`）、`score`（整数 `1..4080`）、`snippet`（原始 UTF-8 摘要字符串，`<= 640` 字节，不含换行与 `...` 装饰前缀）、`left_truncated`（布尔）、`right_truncated`（布尔）。

- **AC1.1**：单测与集成测试覆盖裸查询 `tag:TAG`、结构化 `tags`、二者混用精确去重（17 次重复合法、17 个不同拒绝）、外双引号 `"tag:os irq"` 不拆 `tag:`、tag-only 拒绝、首关键词 `-` 拒绝、无标签时不解析坏头、带标签时任意合格文本坏头报 `METADATA`（包括不匹配该标签的文件）、非文本文件计入 `skipped`、4095 容量 v2 镜像及 `STALE` 前后身份校验。

### R2：`--allow-term-search` 启动开关、Worker 域、官方 SDK 与变异门禁

1. **启动开关与工具列表兼容**：
   - `yan_mcp` 新增无值开关 `--allow-term-search`（重复或带值报 `ERROR USAGE\n` 退出 2）；`serverInfo.version` 保持 `"0035"`。
   - 未传 `--allow-term-search` 时，既有全部 **16 种**开关组合（`--allow-meta`、`--allow-write`、`--allow-graph`、`--allow-image`）的 `tools/list` 原始字节 SHA-256 逐字节不变，调用 `yanos_term_search` 返回 JSON-RPC `-32602`。
   - 传入 `--allow-term-search` 时，在所有已启用既有工具之后追加 `yanos_term_search`（共 32 种组合，6 至 16 个工具）；注解为 `{"readOnlyHint":true,"destructiveHint":false,"idempotentHint":true,"openWorldHint":false}`。
2. **Worker 域、取消回收与响应上限**：
   - 新增独立 worker 结果域 `YAN_MCP_DOMAIN_TERM_SEARCH = 6`（保留 `2` 为非法域），显式映射结果码至错误 token（`INVALID`、`BUSY`、`STALE`、`NOT_FOUND`、`METADATA`、`CORRUPT`、`UNSUPPORTED`、`LIMIT`、`IO`）。
   - `YAN_MCP_TERM_SEARCH` 运行于受控 worker 子进程（单任务互斥 `BUSY`、支持 `notifications/cancelled` / `SIGTERM` 中断与后代回收），管道载荷与单条 JSON-RPC 响应遵守 `YAN_MCP_OUTPUT_MAX = 1048576u`（1 MiB），并纳入 `child` 与 `enqueue` 的 `LIMIT` 回退列表。

- **AC2.1**：未传 `--allow-term-search` 时既有 16 种开关组合 `tools/list` 原始字节 SHA-256 与开启后的原始字节前缀断言全部通过；重复/带值 `--allow-term-search` 退 2 `ERROR USAGE`；非法域 `2` 故障检查保持通过。
- **AC2.2**：官方 Python SDK（`mcp==2.3.0`，`"2026-07-28"` 与 `"2025-11-25"`）端到端测试通过：在无 `.index`/`.gguf`/`llama-server` 环境下完成词项与 `tag:` 交集检索、分页外 top-20 排序及 `yanos_block_read`/`yanos_note_meta` 原文串联，并与生产 Guest `yanfs_terminal.elf` 执行 `search` / `search tag:...` 输出逐项核对一致。
- **AC2.3**：`mcp_mutation` 扩充 `0046` 关键守卫变异体（门控、tag-only 拒绝、Worker 域/错误映射、`STALE` 校验等），全部指定 owner 与具体断言检出，**0 存活**。

## IMPLE PLAN

1. **PR-1（规格立项 + R1 + R2 实现与验证）**：落库决策 `0011` 与规格 `0046`（独立文档提交）→ `tools/mcp_term_search.h/.c` 只读服务与 Schema（`0046 R1`）→ `tools/mcp_protocol.*`、`tools/mcp_worker.*`、`tools/yan_mcp.c` 最小接入及单测、stdio 测试、`mcp==2.3.0` SDK + Guest 交叉验收与 `mcp_mutation` 扩充（`0046 R2`，非测试生产代码总新增 `<= 400` 行）→ 追加 `VERIFY 执行记录`（独立文档提交）。
2. **PR-2（阶段交付文档收口）**：`0046` 与 `docs/specs/README.md` 状态归口 `Implemented`，同步 `README.md`、`docs/STATUS.md`、`docs/STATUS-history.md`、`docs/mcp-write-tools.md`、`docs/dsh-mcp-quickstart.md`。

## VERIFY 执行记录

### R1 + R2 本地实现、回归与独立审查（2026-12-26）

- **源码提交与预算**：纯文档规格锁定提交 `ab62854`（变基自 `980dc62`）；代码与测试分两条提交：`0c4ccb8`（`0046 R1`）与 `8a359da`（`0046 R2`）。非测试生产代码毛新增 `373` 行（`<= 400` 行）：`tools/mcp_term_search.*` 复用 `os/search_terms.*` 与 `os/search_terms_linear.*` 实现纯内存查询与 `tag:` 合并语法预检、无推理进程只读检索与前后 `source_sha256` 一致性核对；`tools/yan_mcp.c`、`tools/mcp_protocol.*`、`tools/mcp_worker.*` 接入 `--allow-term-search`、`YAN_MCP_DOMAIN_TERM_SEARCH = 6`（保留 `2` 为非法域）与 `yanos_term_search`（`serverInfo.version` 保持 `"0035"`，未传 `--allow-term-search` 时全部 16 种既有开关组合 `tools/list` 原始字节 SHA-256 逐字节不变）。
- **本机实测计数与耗时（冻结树 `8a359da00f695732f5428461281bf575f21ada10`）**：
  - Linux/WSL Release 全配置（开启 `YAN_BUILD_TOOLS`、`YAN_BUILD_SEMANTIC`、`YAN_ENABLE_MUTATION_TESTS`、`YAN_MCP_SDK_PYTHON`，总注册 `214` 项 = 默认 `196` 项 + 实际变异 `18` 组）：`ctest -E '_mutation$' -j4` **196/196 通过（0 跳过，350.40 s）**，完整日志 `build/20261226-0046/wsl-release-default-ctest.log`（`B1` 修复后复跑全部新增/关联套件 `5/5` 通过）。
  - 实际变异检查：`mcp_mutation`（34 个变异体 = 既有 29 + 新增 `0046` 5 项，含 `baseline`/`no-effect`/`wrong-owner`/`wrong-assertion` 控制）**1/1 通过，34/34 指定 owner 断言杀灭，0 存活（212.95 s）**；`search_terms_mutation`（`36.82 s`）与 `terminal_mutation`（`49.63 s`）亦均 **0 存活**。
  - Linux/WSL Debug + ASan/UBSan（MCP、词项检索与 Guest 套件）：`20/20` + `20/20` 两组定向回归及 `B1` 修后复测 `5/5`（`6.23 s`）均 **100% 通过（0 跳过，零泄漏/零 UB）**；官方 `mcp==2.3.0` SDK 验收 `mcp_term_search_sdk` 同时覆盖 `"2026-07-28"` 与 `"2025-11-25"` 双协议模式、无 `.index`/`.gguf`/`llama-server` 运行、块/元数据读取串联及与生产 Guest `yanfs_terminal.elf` `search` / `search tag:...` 逐项逐行一致核对。
  - Windows 原生 MSVC 19.44（Debug，`/W4 /WX /utf-8`）：默认套件 **94/94 通过（0 跳过，110.25 s）**，完整日志 `build/20261226-0046/win-msvc-default-ctest.log`。
- **独立审查轮次**：外部 `dsh` 当前不可用（项目所有者已确认）；按所有者指令由内置独立只读审查子 Agent（会话 `67741510`）完成 2 轮审查：R1 检出 `B1`（`term_search_arguments` 调用外层 `fields` 而非 `fields4`，未拒绝 `arguments._meta`），先补充负例复现 `:FAIL: Expected 22 Was 21` 后改为 `fields4`，同一会话 R2 复核 **PASS（0 阻塞项）**；R1 非阻塞建议 `N1`–`N5`（含范围外历史 `list_arguments`/`graph_arguments` 的 `fields` 调用核对）已创建 `follow-up` [Issue #211](https://github.com/YanBo-maker/YanOS/issues/211) 追踪。证据目录：`build/20261226-0046/`。
- **远端三平台精确 head CI 与合入归档**：[PR #210](https://github.com/YanBo-maker/YanOS/pull/210) 精确 head `cc078472a87fef0e3a8f369971dde96ba5b08259` 在 GitHub Actions [Run `51908488777`](https://github.com/YanBo-maker/YanOS/actions/runs/51908488777) 三任务全绿（0 `Skipped`，72 条 4095 原始性能记录）：`ubuntu-22.04` Release 默认 `196/196` + `yanfs_mutation` `100%`（artifact `17896579984`）、`ubuntu-22.04` Debug+ASan 默认 `196/196` + `yanfs_mutation` `100%`（artifact `17897416256`）、`windows-2022` Debug Host 默认 `94/94`（artifact `17897180404`）。已按 merge commit 合入 `main`（`48e3e83d93cdf3cfea5ceba780595d6c71e57d3a`），并按 0034 R7 完成 `MONITOR_REPORT.md` 仓库外归档与 SHA-256 三向校验。
