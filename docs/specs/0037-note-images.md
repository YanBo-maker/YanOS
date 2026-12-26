# 0037：笔记图片存储、终端观察与 MCP 读写工具

- **意图**：在不改变 YanFS 盘上格式、`[[NAME#ID]]` 块引用与 `links` 元数据语义的前提下，支持为笔记导入和读取图片：图片原字节存放在镜像旁 `<realpath(image)>.assets/img/`（单张上限 1 MiB），镜像内以纯文本 `img.index` 登记 `名称 字节数 sha256` 从而自动纳入 `0035` 整库 `source_sha256`；Guest 终端通过 `images NAME` 观察正文中引用的图片及断链状态，Agent 通过受控 MCP 工具从启动指定的导入目录预览/原子导入（含同哈希缺失旁置文件补回）并按来源身份读取校验后的 MCP `image` 内容。依据：[0003 决策记录](../decisions/0003-file-limit-and-images.md)、[0010 决策记录](../decisions/0010-0037-image-index-and-repair.md)。
- **状态**：Implemented
- **supersedes**：无。扩展 [0022](0022-terminal-file-operations.md)/[0032](0032-block-references.md) 的可选 Shell 观察命令，以及 [0033](0033-block-mcp-navigation.md)/[0035](0035-agent-writable-knowledge.md) 的可选 MCP 工具集合；既有默认工具列表与所有旧命令逐字节保持。
- **成功标准**（从闫博的角度看）：
  1. 在笔记正文中写 `![[diagram.png]]`，在 Guest 终端执行 `images note.txt` 能看到每处图片引用的行号、字节范围、所属具名块以及该图片在 `img.index` 中是否已登记（未登记明确显示 `DANGLING`，`links note.txt` 的行为丝毫不变）。
  2. 普通笔记库与学习笔记库的图片各自跟着镜像走（`notes.img.assets/img/` 与 `learning.img.assets/img/`），互不串库；用 `yan_migrate` 离线扩容镜像后，图片与 `img.index` 连同 `source_sha256` 原样可用。
  3. 闫博退出 Guest 终端后，Agent 从启动指定的导入目录导入图片时，先 `dry_run: true` 预览将写入的 `img.index` 新文本、行 `diff` 与图片字节数/`sha256`，经闫博在同一会话确认后再带 `expected_source` 原子提交；当某张已登记图片的旁置文件意外丢失而导入目录中有完全同字节数与同 SHA-256 的原图时，可经同一确认流程安全补回旁置文件；Guest 终端开着时返回 `BUSY`，零写入。
  4. Agent 调用只读图片工具读取已登记图片时，工具核对 `.assets/img/<name>` 的实际大小和 SHA-256 与 `img.index` 完全一致后，才返回标准 MCP `image` 内容；磁盘图片缺失或字节被篡改时明确报错，绝不返回未校验字节。
  5. 不带新开关 `--allow-image` 启动 `yan_mcp` 时，既有 8 种开关组合的 `tools/list`、`serverInfo.version`（`"0035"`）和所有旧工具行为逐字节不变。

## 三栏边界

| 已决定 | 禁止 | 未规定（留给实现者） |
|---|---|---|
| 图片字节存放在 `<realpath(image)>.assets/img/<NAME>`；单张 `1..1048576` 字节（1 MiB） | 在 MCP 参数中接受任意 Host 路径、`..` 或子目录；跟随符号链接 | 内部临时文件命名（须位于目标同目录以便原子 `rename`） |
| 图片仅从 `yan_mcp` 启动参数 `--image-import-dir DIR` 指定的平面导入目录复制 | 无导入目录配置时从工作目录或任意路径兜底读取 | 工具 `description` 的具体措辞 |
| 镜像内唯一登记文件名为 `img.index`，每行 `NAME BYTES SHA256\n`，按 `NAME` ASCII 严格递增且无重复；对 `0025`–`0045` 保持零特判（[决策 0010](../decisions/0010-0037-image-index-and-repair.md)） | 新增二进制盘上结构或改 YanFS v1/v2 目录格式；不经 `img.index` 直接扫 Host 目录充当事实源 | — |
| 正文图片引用语法为单行 `![[IMG]]`（不含 `#`），与 `0032` 的 `[[NAME#ID]]` 语法互不干扰 | 修改 `0028` `links`/`backlinks`/`related` 或 `0032` `block refs`/`backlinks` 的既有输出 | — |
| 支持四种光栅格式，须同时满足小写扩展名与文件头魔数一致：`.png`、`.jpg`/`.jpeg`、`.webp`、`.gif` | 仅凭扩展名放行任意二进制或脚本（如伪装成 `.png` 的文本/HTML/SVG） | — |
| 新增独立开关 `--allow-image`：只读暴露 `yanos_image_list`、`yanos_image_read`；同时开启 `--allow-image` 与 `--allow-write` 时追加 `yanos_image_import` | 未传 `--allow-image` 时改变任何既有 `tools/list`；推进 `serverInfo.version`（保持 `"0035"`） | — |
| 导入写入复用 `<realpath(image)>.lock` 排他锁、`dry_run` 预览、`expected_source` 校验与整镜像临时副本 `fsync + rename`；允许同哈希缺失旁置文件补回（[决策 0010](../decisions/0010-0037-image-index-and-repair.md)） | 删除已登记图片、改名、覆盖不同哈希已登记图片、静默覆盖已损坏旁置文件、无身份提交、Guest 持锁期间写盘 | — |

## 与既有模块的兼容性声明

- `img.index` 占用镜像根目录 1 个文件槽（容量为 `N` 的镜像在创建 `img.index` 后剩余最多 `N - 1` 个普通文件槽；已满 `N` 槽且尚无 `img.index` 时首次导入图片返回 `DIRECTORY_FULL`）。
- 按 [决策 0010](../decisions/0010-0037-image-index-and-repair.md) 保持 `0025`–`0045` 已锁定代码零特判：在 `0025` `grep`、`0026` `search`、`0029` `semantic_corpus`（按普通无头文本分段并计入 8192 段上限，更新 `img.index` 使语义索引自然变 `STALE`）及无 `tag:` 过滤的 `0027`/`0041` `meta list` / `yanos_note_list` 中，`img.index` 按普通无头文本被观察；在 `0028` `backlinks`/`related`、`0032` `block backlinks` 与 `0044` `knowledge_graph` 中作为无头无块文本扫过（产生 0 条记录，不计入非文本 `skipped`）。Guest `edit`/`write`/`rm` 与 `0035` 写工具接口不改写；若 `img.index` 被人工改坏，图片命令与图片 MCP 工具精确报告 `IMAGE_INDEX`，不崩溃、不损坏文件系统。

## INTENTION

`0035` 与 `0036` 已支持最多 4095 篇笔记及 Agent 受控写回，但系统学习与体系结构笔记常包含寄存器布局图、中断路由图或状态机草图。将最大 1 MiB 的二进制图片全部塞进 YanFS 连续 extent 会迅速耗尽镜像块并加剧外部碎片；而仅把图片散落在 Host 目录又会脱离 `0030`/`0035` 的 `source_sha256` 库身份保护，且 Guest 终端无法感知图片引用是否断链。

本规格落实[决策 0003](../decisions/0003-file-limit-and-images.md) 与 [决策 0010](../decisions/0010-0037-image-index-and-repair.md) 的混合设计：Host 旁置目录 `.assets/img/` 承载图片字节，YanFS 内的规范化文本文件 `img.index` 承载清单与 SHA-256 摘要。这样 `source_sha256` 天然覆盖图片登记状态，Guest 仅凭 YanFS 即可完成 `images NAME` 引用与断链检查，Host/MCP 读取时通过 `img.index` 强校验旁置文件完整性，`0036-R7` 已有的 `.assets` 递归离线迁移亦可无缝衔接。

## SPEC

### R1：图片命名、魔数类型、`img.index` 清单与正文 `![[IMG]]` 语法

1. **图片名称与格式校验**：
   - 登记图片名须满足 YanFS 文件名规则（1–31 字节 `[A-Za-z0-9._-]`，不为 `.` 或 `..`），且不得为 `img.index`。
   - 后缀必须精确匹配以下四种小写扩展名之一，且图片内容前若干字节必须匹配对应魔数（大小写精确，不接受 `.svg`）：
     - `.png` -> `image/png`：`>= 8` 字节，前缀 `89 50 4E 47 0D 0A 1A 0A`。
     - `.jpg` 或 `.jpeg` -> `image/jpeg`：`>= 3` 字节，前缀 `FF D8 FF`。
     - `.webp` -> `image/webp`：`>= 12` 字节，偏移 `0..3` 为 `RIFF` 且偏移 `8..11` 为 `WEBP`。
     - `.gif` -> `image/gif`：`>= 6` 字节，前缀 `GIF87a` 或 `GIF89a`。
   - 单张图片大小 `BYTES` 必须满足 `1 <= BYTES <= 1048576`（1 MiB）；0 字节报 `INVALID_IMAGE`，超过 `1048576` 字节报 `TOO_LARGE`，名称或扩展名不合法报 `INVALID`，魔数与扩展名不匹配报 `INVALID_IMAGE`。
2. **`img.index` 规范格式**：
   - 位于 YanFS 根目录，文件名为精确的 `img.index`。文件不存在或大小为 0 字节均合法，表示已登记图片数为 0。
   - 非空时须为纯 ASCII 文本，不含 `@yan-note` 头、NUL、CR 或尾随空格，每条记录占一行并以单个 LF（`0x0A`）结尾（含末行）：
     `<NAME> <BYTES> <SHA256>\n`
     字段间恰好一个 ASCII 空格（`0x20`）；`<NAME>` 符合 R1.1 图片名称与四类小写扩展名规则；`<BYTES>` 为无前导零十进制整数 `1..1048576`；`<SHA256>` 为 64 位小写十六进制 `[0-9a-f]{64}`。
   - 各行按 `<NAME>` 无符号字节（ASCII）顺序**严格递增**（天然禁止重复 `<NAME>`）。最多容纳 `YAN_IMAGE_INDEX_MAX = 1024` 条记录（最大约 108 KiB，超出报 `IMAGE_LIMIT`）；任何语法、排序、重复或字段越界错误均报 `IMAGE_INDEX`。
3. **正文图片引用语法 `![[IMG]]` 与不吞字节状态机**：
   - 在通过 `0032` 文本资格校验的笔记正文（跳过可选合法 `0027` `@yan-note` 头之后，且不在 `@block` 标记行内）中从左至右扫描单行字面串 `![[IMG]]`：以 `![[` 开始，紧跟满足 YanFS 1–31 字节名称规则且不为 `img.index`、不含 `#` 的 `IMG`（允许任意满足 YanFS 名称规则的扩展名进入引用候选，未在 `img.index` 登记时直观显示为 `DANGLING`），紧接 `]]`，不跨物理行。
   - **状态机回退不变量**：任何非完成匹配状态遇到字节 `'!'` 时，必须立即将 `'!'` 作为新候选起点切至 `IMG_OPEN1`（记录 `start = current_offset`），绝不吞掉紧随其后的新候选；因此 `!![[a.png]]`、`![![[a.png]]`、`![[a.png![[b.png]]`、`![[a.png]![[b.png]]` 及 31 字节名称溢出处紧跟 `'!'` 均能精确识别后续合法 `![[...]]`。遇到 `![[a.txt#b]]` 时因含 `#` 放弃图片匹配，同时不影响 `0032` 独立识别其中的 `[[a.txt#b]]`。
   - 每处命中记录：源文件 `source`、所属具名块（位于合法 `@block ID` 内容区内为 `#ID`，首 `@block` 前或无块文件为 `NONE`）、物理行号 `line`（从 1 计，含头行）、包含 `!` 至末尾第二个 `]` 的半开字节范围 `[start, end)` 及目标名 `target`。

- **AC1.1**：纯格式模块在 Linux（GCC `-Wall -Wextra -Wpedantic -Werror`）与 Windows（MSVC `/W4 /WX`）均可独立编译测试；覆盖四类魔数正反例、0 B / `1048576` B / `1048577` B、`img.index` 严格递增/重复/CRLF/前导零/缺末 LF/1025 条超限。
- **AC1.2**：测试覆盖 `!![[a.png]]`、`![![[a.png]]`、`![[a.png![[b.png]]`、`![[a.png]![[b.png]]`、31 字节溢出接 `![[b.png]]` 以及与 `[[note.txt#blk]]`、`![[note.txt#blk]]`、`@kg`、`@yan-note` 头同处一文时的互不干扰。

### R2：Guest 只读服务与 Shell `images NAME` 命令

1. **分层与内存预算**：
   - 新增纯格式层 `os/note_images_format.h/.c` 与只读文件系统服务 `os/note_images.h/.c`，通过可选绑定 `yan_shell_bind_images(YanShell *, YanImageContext *)` 接入 `os/shell.h/.c`，在 `apps/yanfs_terminal/main.c` 静态注入。
   - 未绑定时 `YanShell` 命令集与 `help` 逐字节不变（`images` 返回 `UNKNOWN_COMMAND`）；绑定后 `help` 在块命令帮助段后追加 `images NAME: list a note's referenced images and registry state\r\n`。
   - `YanImageContext` 仅含有界流式缓冲、块/头解析工作区与前 20 项结果槽（`_Static_assert(sizeof(YanImageContext) <= 16384u)`），不分配按文件容量增长的 arena 表，不占用 `0019` 4 KiB 任务栈，保持 Guest 32 MiB 预算与既有 arena 字节账不变。
2. **`images NAME` 固定错误顺序与输出**：
   - 仅 SHELL 模式可用；参数须恰好为一个合法 YanFS 文件名 `NAME`（语法或名称非法输出 `ERROR USAGE\r\n`，零 I/O）。
   - **固定检验顺序**：① 检查 `NAME` 是否存在（缺失报 `NOT_FOUND`）→ ② 流式完整校验 `NAME` 的文本资格（`INVALID_TEXT`）、可选 `@yan-note` 头（`METADATA`）与 `@block` 结构（`BLOCK_FORMAT` / `AMBIGUOUS` / `LIMIT`），同时收集总引用数 `total` 与前 20 处引用 → ③ 若 `img.index` 存在于 YanFS，完整流式校验其 R1.2 规范格式（损坏报 `IMAGE_INDEX`，超 1024 条报 `IMAGE_LIMIT`，即使 `total == 0` 亦执行该检查以暴露损坏清单）并解析前 20 处目标的登记状态；若 `img.index` 不存在，所有引用状态均为 `DANGLING`。任一错误发生时零 `IMAGE` 行、零 `OK` 回执。
   - 输出前 20 处出现（`shown = min(total, 20)`，CRLF）：
     - 已登记：`IMAGE source=NAME block=SOURCE line=L bytes=S:E target=IMG state=OK size=BYTES sha256=SHA256\r\n`
     - 未登记：`IMAGE source=NAME block=SOURCE line=L bytes=S:E target=IMG state=DANGLING\r\n`
     - 回执：`OK images total=T shown=K\r\n`（零引用直接输出 `OK images total=0 shown=0\r\n`）。全程零写盘。

- **AC2.1**：Guest 终端与原生单元测试覆盖无块/多块归属、`>20` 处截断与 `total`、`img.index` 缺失/正常/损坏（含 `total==0` 时 `img.index` 损坏仍报 `IMAGE_INDEX`）、`NAME` 各类内容错误优先级，以及 `links NAME` 输出逐字节不变。
- **AC2.2**：`layering_gate`、4095 满库 Guest 内存预算、arena 精确记账与性能确定性门禁保持通过。

### R3：Host 旁置图片读写核心（`host/image_assets.*`，Linux/WSL）

1. **单次 `realpath`、权限与无 16 KiB 限制的底层镜像替换**：
   - 每次调用先对 `IMAGE` 执行单次 `realpath`（`ENOENT`/`ENOTDIR` 返回 `NOT_FOUND`，其余失败返回 `IO`），后续 `.lock`、`.assets`、`.assets/img` 与镜像打开（带 `O_NOFOLLOW | O_CLOEXEC`）统一基于该真实路径派生。
   - 目录与文件创建权限对齐 `0036-R7`（`host/image_migrate.c`）：新建 `.assets` 与 `.assets/img` 使用 `0700`，新建图片文件与镜像临时副本使用 `0600`（或继承原镜像权限）。逐级使用 `open` / `mkdirat` / `openat` + `O_NOFOLLOW | O_CLOEXEC` 并校验 `fstat`（拒绝符号链接、FIFO、设备与异常目录）。
   - 在 `host/note_write.*` 中抽出不带 `16384` B 编辑器上限的底层持锁整镜像临时副本写文件辅助入口供 `img.index`（最高约 108 KiB）复用，原 `yan_note_write` / `yan_note_write_locked` 的 `16384` B 笔记契约保持一字不改。
2. **只读核验读取**：
   - 参数预检（`NAME` 不符合 R1.1 四类图片命名规则返回 `INVALID`，零 I/O）→ 打开镜像观察摘要 `A` → 若指定 `expected_source` 且 `A != expected_source` 立即返回 `STALE` → 读取并校验 `img.index`（`IMAGE_INDEX` / `IMAGE_LIMIT`）→ 查找 `NAME`（未登记返回 `NOT_FOUND`）→ `openat` + `O_NOFOLLOW` 读取 `.assets/img/<NAME>`（缺失返回 `ASSET_MISSING`；非常规文件返回 `IO`；长度不等于 `BYTES`、多读 1 字节未见 EOF、魔数不符或实算 SHA-256 不等于清单 `SHA256` 均返回 `ASSET_CORRUPT`）→ 关闭并重开镜像观察摘要 `B`（`A != B` 返回 `STALE`）→ 发布结果。期间在源枚举/读取边界轮询 `cancel`。
3. **受控预览、同哈希缺失补回与两步原子导入**：
   - **纯内存预检（零锁零 I/O）**：先校验 `SOURCE_NAME`（1–31 字节合法平面名，禁 `/`、`\`、`.`、`..`）与 `NAME`（符合 R1.1 四类图片名），以及 `dry_run == false` 时必填 `expected_source`（违者返回 `INVALID`）；再检查 `IMPORT_DIR` 是否已配置（未配置返回 `DEPENDENCY`）。
   - **加锁与导入源读取**：`dry_run: true` 拿 `LOCK_SH | LOCK_NB`，`dry_run: false` 拿 `LOCK_EX | LOCK_NB`（冲突报 `BUSY`）。以 `O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC` 打开 `IMPORT_DIR`，`openat` + `O_NOFOLLOW` 读取 `SOURCE_NAME`（缺失 `NOT_FOUND`；符号链接/非常规文件/EOF 探测漂移 `IO`；0 字节或魔数与 `NAME` 扩展名不符 `INVALID_IMAGE`；`> 1048576` 字节 `TOO_LARGE`），算得 `(BYTES, SHA256)`。
   - **错误优先级与分支规则（对齐 `0035`/`0041` 与 [决策 0010](../decisions/0010-0037-image-index-and-repair.md)）**：
     挂载镜像观察当前 `source_sha256` 并校验现有 `img.index`（损坏报 `IMAGE_INDEX`）：
     1. **幂等检查**：若 `NAME` 已在 `img.index` 登记、`(BYTES, SHA256)` 完全相同，且 `.assets/img/<NAME>` 为常规文件、大小与实读 SHA-256 亦匹配 → `dry_run: true` 返回空 `diff` 预览；`dry_run: false` 直接返回成功并带 `"unchanged": true`（不因 `expected_source` 差异报 `STALE`，零写盘）。
     2. **`STALE` 检查**：当 `dry_run == false` 且 `expected_source != current_source_sha256`（或 `dry_run == true` 显式传了不匹配的 `expected_source`）→ 立即返回 `STALE`，零写盘。
     3. **已登记同名分支（同哈希缺失补回 vs 损坏/冲突拒绝）**：若 `NAME` 已在 `img.index` 登记：
        - 当导入文件 `(BYTES, SHA256)` 与清单记录**不同** → 返回 `EXISTS`；
        - 当导入文件 `(BYTES, SHA256)` 与清单记录**相同**，而 `.assets/img/<NAME>` 已存在但非常规文件或大小/SHA-256 不符 → 非常规/符号链接返回 `IO`，内容不符返回 `ASSET_CORRUPT`（绝不静默覆盖篡改现场）；
        - 当导入文件 `(BYTES, SHA256)` 与清单记录**相同**，且 `.assets/img/<NAME>` 因 `ENOENT` **缺失** → 进入**同哈希旁置补回**：`dry_run: true` 返回空 `diff` 预览并带 `"repaired_asset": true`（零写盘）；`dry_run: false` 在 `LOCK_EX` 下执行第 1 步排他临时文件 `fsync + renameat` 补回 `.assets/img/<NAME>`（无需重写 YanFS 镜像，`source_sha256 == previous_source_sha256`，响应带 `"repaired_asset": true`）。
     4. **容量检查（新登记图片）**：已达 `1024` 条报 `IMAGE_LIMIT`；尚无 `img.index` 且目录槽已满报 `DIRECTORY_FULL`。
   - **新登记图片两步原子提交与 `(st_dev, st_ino)` 归属回滚**：
     - `dry_run: true`：仅在内存生成新 `img.index` 文本与行级 `diff` 返回，不创建 `.assets` 或临时文件。
     - `dry_run: false`：
       1. 按需创建 `.assets` / `.assets/img`（`0700`，记录本次是否新建目录及其 `(st_dev, st_ino)`），在 `.assets/img` 内创建排他临时文件（`0600`）写入并 `fsync` → `close` → `renameat` 为 `<NAME>`（记录落地文件的 `(st_dev, st_ino)`）→ `fsync` `.assets/img`（及新建的父目录）。若 `renameat` 前失败，立即 `unlinkat` 临时文件并逆序 `unlinkat(..., AT_REMOVEDIR)` 本次新建的空目录。
       2. 在同一把 `LOCK_EX` 内通过无 16 KiB 上限的整镜像临时副本更新 `img.index` → `fsync` 镜像临时副本 → `rename` 替换原镜像 → `fsync` 镜像所在目录。
       3. 若第 2 步在镜像 `rename` 前失败：核对 `<NAME>` 的 `(st_dev, st_ino)` 仍为本轮第 1 步创建的对象后 `unlinkat` `<NAME>`，并逆序移除本轮新建的空目录；若回滚清理本身也失败，返回 `IO`。若镜像 `rename` 已完成而目录 `fsync` 失败，置 `committed = true` 并报 `IO`。

- **AC3.1**：`--wrap` 故障注入证明第 1 步及第 2 步 `rename` 前任意系统调用失败时，原镜像与 `source_sha256` 零变化且本次新建的旁置文件/空目录按 `(st_dev, st_ino)` 精确回滚；镜像 `rename` 后目录 `fsync` 失败报 `committed == true`。
- **AC3.2**：路径安全与边界测试覆盖路径穿越、符号链接（导入源/`.assets`/`.assets/img`/镜像）、FIFO、魔数伪造、`0` / `1048576` / `1048577` 字节、幂等 `unchanged`、同哈希缺失旁置补回 `repaired_asset`、同哈希已损坏旁置拒绝 `ASSET_CORRUPT`、不同内容 `EXISTS` 及 `幂等 → STALE → 已登记分支 → 容量` 精确优先级。
- **AC3.3**：`yan_run --disk-image` 持锁互斥返回 `BUSY`；`yan_migrate` 离线扩容后 `source_sha256`、`img.index` 与 `.assets/img/*` 原样可用。

### R4：MCP 启动开关、管道帧扩展与三个图片工具（`tools/mcp_image.*`）

1. **启动参数与工具列表兼容**：
   - `yan_mcp` 新增无值开关 `--allow-image` 与可选带值参数 `--image-import-dir DIR`（重复、缺值或空值均报 `ERROR USAGE\n` 退出 2；启动时不访问 `DIR`）。
   - 未传 `--allow-image` 时，既有 8 种开关组合的 `tools/list` 逐字节不变，调用图片工具名返回 JSON-RPC `-32602`；所有组合下 `serverInfo.version` 保持 `"0035"`。
   - 传入 `--allow-image` 时，在所有已启用既有工具之后按固定顺序追加：`yanos_image_list`、`yanos_image_read`，以及（仅当 `--allow-write` 同时开启时）`yanos_image_import`。
2. **Worker 域、管道帧上限与背压边界**：
   - 新增独立 worker 结果域 `YAN_MCP_DOMAIN_IMAGE = 5`（保留 `2` 为非法域不占用），显式映射 `YanImageAssetResult` 至错误 token（`INVALID`、`INVALID_IMAGE`、`TOO_LARGE`、`BUSY`、`STALE`、`EXISTS`、`NOT_FOUND`、`IMAGE_INDEX`、`IMAGE_LIMIT`、`DIRECTORY_FULL`、`NOSPACE`、`ASSET_MISSING`、`ASSET_CORRUPT`、`DEPENDENCY`、`CORRUPT`、`UNSUPPORTED`、`IO`）。
   - `YAN_MCP_IMAGE_READ` 的 worker 管道载荷及单条 JSON-RPC 响应上限设为 `YAN_MCP_IMAGE_OUTPUT_MAX = 1572864u`（1.5 MiB，`start_task`/`read_worker`/`child`/`yan_mcp_worker_frame_valid`/`yan_mcp_reply_ex` 按 `request->kind == YAN_MCP_IMAGE_READ` 选择该上限，其余所有工具保持 `YAN_MCP_OUTPUT_MAX = 1048576u` 一字不改；`enqueue` 的 `LIMIT` 回退列表同步纳入 `YAN_MCP_IMAGE_LIST` 与 `YAN_MCP_IMAGE_READ`）。
   - 父进程总输出队列上限保持 `YAN_MCP_QUEUE_MAX = 2097152u`（2 MiB）；标准串行请求下 `1,048,576` B 满额图片响应稳妥入队，stdout 背压超队列上限沿用既有退出码 5 `ERROR OUTPUT_OR_IO` 契约。
3. **三个工具契约**：
   - **`yanos_image_list`**：可选 `expected_source`（64 位小写 hex）、可选 `offset`（`0..1024`，缺省 `0`；`offset > 0` 时必须同时提供 `expected_source`，否则报 `INVALID`）。返回从 `offset` 起最多 20 条已登记图片（`schema_version: 1`, `operation: "image_list"`, `source_sha256`, `total`, `offset`, `shown`, `complete`, `next_offset`, `images: [{name, bytes, sha256, mime_type}]`）。
   - **`yanos_image_read`**：必填 `name`（1–31 字符），可选 `expected_source`。Worker 返回结构化头与原始图片字节，`yan_mcp_reply_ex` 直接构造单份 Base64：
     - `structuredContent`（匹配 `outputSchema`，不含 Base64）：`{"schema_version": 1, "operation": "image_read", "source_sha256": "...", "name": "...", "bytes": N, "sha256": "...", "mime_type": "..."}`；
     - `content[0]`：`{"type": "image", "data": "<RFC4648 标准 Base64>", "mimeType": "<mime>"}`；
     - `content[1]`：`{"type": "text", "text": "<与 structuredContent 一致的紧凑 JSON>"}`。
   - **`yanos_image_import`**：必填 `source_name`、`name`，可选 `dry_run`、`expected_source`。父进程同步执行；未传 `--image-import-dir` 返回 `{"code": "DEPENDENCY"}`；预览与提交结果在触发同哈希缺失旁置补回时带可选布尔字段 `"repaired_asset": true`；预览与确认纪律同 `0035-R9`。

- **AC4.1**：未传 `--allow-image` 时既有 8 种开关组合 `tools/list` 逐字节不变；新增组合工具顺序、重复/空参 `USAGE`、`offset > 0` 缺 `expected_source` 拒绝及非法域 `2` 故障检查全部通过。
- **AC4.2**：官方 Python SDK（`mcp==2.3.0`，`"2026-07-28"` 与 `"2025-11-25"`）端到端测试通过：覆盖 `dry_run` → 满 `1,048,576` B PNG 及 JPEG/WebP/GIF 导入 → `yanos_image_list` 分页 → `yanos_image_read` 解码原字节与 SHA-256 一致 → 篡改 1 字节报 `ASSET_CORRUPT`、删旁置文件报 `ASSET_MISSING` → 同哈希补回 `repaired_asset: true` 后再次读取恢复正常 → Guest `yanfs_terminal.elf` 执行 `images note.txt` 读回一致。
- **AC4.3**：新增 `note_images_mutation` 实际变异组与扩充后的 `mcp_mutation` 组均 **0 存活**（指定 owner 断言归属）。

## IMPLE PLAN

1. **PR-1（R1 + R2）**：`os/note_images_format.*`、`os/note_images.*`、`os/shell.*`、`apps/yanfs_terminal/main.c` + 跨平台单测、Guest 验收与 `note_images_mutation`。
2. **PR-2（R3）**：`host/note_write.*` 底层无 16 KiB 上限替换辅助 + `host/image_assets.*` + 路径安全、两阶段故障注入回滚、同哈希缺失补回、`yan_run` 锁互斥与 `yan_migrate` 联合测试。
3. **PR-3（R4）**：`tools/mcp_image.*` + `mcp_protocol`/`mcp_worker`/`yan_mcp` 最小适配 + stdio 测试、满 1 MiB 图像传输、`mcp==2.3.0` 官方 SDK 验收与 `mcp_mutation` 扩充。
4. **PR-4（文档交付）**：`0037` `VERIFY 执行记录`、`README.md`、`docs/STATUS.md` 三处及 `docs/STATUS-history.md`、`docs/specs/README.md` 同步。

## VERIFY 执行记录

### R1 + R2 本地实现、回归与独立审查（2026-12-25）

- **源码提交与预算**：纯文档规格锁定提交 `bc5efd6`；代码与测试分两条提交：`a98951e`（`0037 R1`）与 `fd8c482`（`0037 R2`）。非测试生产代码新增 `399` 行（净增 `384` 行，`<= 400` 行），`sizeof(YanImageContext) <= 16384` 静态断言成立，零 `YanArena` 分配，`layering_gate` 扫描 `os/` 56 文件通过。
- **本机实测计数与耗时（冻结树 `fd8c4822b2e5c12a43fad7eb08ff059d158c0bd0`）**：
  - Linux/WSL Release 全配置（开启 `YAN_BUILD_TOOLS`、`YAN_BUILD_SEMANTIC`、`YAN_ENABLE_MUTATION_TESTS`、`YAN_MCP_SDK_PYTHON`，总注册 `206` 项 = 默认 `188` 项 + 实际变异 `18` 组）：`ctest -E '_mutation$' -j4` **188/188 通过（0 跳过，258.86 s）**，完整日志 `build/20261225-0037-r1-r2/wsl-release-default-ctest.log`。
  - 实际变异检查：`note_images_mutation`（12/12 变异体由指定 owner 及断言检出，0 存活）、`terminal_mutation`（0 存活）、`note_blocks_mutation`（0 存活）均 100% 通过。
  - Linux/WSL Debug + ASan/UBSan（定向图片套件）：`note_images_format`、`note_images`、`note_images_mutation_gate`、`guest_note_images` **4/4 通过（3.41 s）**。
  - Windows 原生 MSVC 19.44（Debug，`/W4 /WX /utf-8`）：全目标零警告编译，默认套件 **94/94 通过（0 跳过，245.33 s）**。
- **独立审查轮次**：外部 `dsh` 当前不可用（项目所有者已确认）；按所有者指令由内置独立只读审查子 Agent（会话 `5e14666b`）完成 2 轮审查：R1 检出 `B1`（`os/note_images.c` 栈数组未初始化尾字节拷贝）与 `B2`（测试文件 MSVC `C4996`/`C4295`），修复后同一会话 R2 复核 **PASS（0 阻塞项）**。证据目录：`build/20261225-0037-r1-r2/`。
- **远端精确 head CI 与合入记录**：[PR #204](https://github.com/YanBo-maker/YanOS/pull/204)（精确 head `b6c05a24d3ef4cee6c7c5390b9a637a3754a13ea`，CI Run [`51861194824`](https://github.com/YanBo-maker/YanOS/actions/runs/51861194824)）三平台全绿：`ubuntu-22.04` Release `188/188`（artifact `17879040536`）、Debug+ASan `188/188`（artifact `17879048349`，均含 `yanfs_mutation` 100% 通过与 36 条 4095 性能原始记录 oracle 复核）、`windows-2022` Debug `94/94`（artifact `17877842121`），0 跳过；已合入 `main`（`2201f034eeffa35cc0ee06760e75194ae94e69cc`）。

### R3 本地实现、回归与独立审查（2026-12-26）

- **源码提交与预算**：代码与测试单条提交 `1d5fd43`（`0037 R3`，变基自 `2201f03`；与审定冻结树 `4e41739c5de8f1cc8ad25e9d28b5f4696602387f` 逐字节同树）。非测试生产代码毛新增 `389` 行（净增 `342` 行，`<= 400` 行）：`host/note_write.*` 下沉单次 `realpath` 后的 `yan_image_lock_resolved` 与不带 `16384` B 编辑器上限的 `yan_image_write_raw_locked`（原 `yan_note_write*` 16 KiB 契约保持不变），`host/image_assets.*` 实现只读核验读取、分页列举、受控 `dry_run` 预览、同哈希缺失旁置安全补回与两步原子导入及 `(st_dev, st_ino)` 归属回滚。
- **本机实测计数与耗时（冻结树 `1d5fd43fb930e1bd3797ced87500924ccf22e350`）**：
  - Linux/WSL Release 全配置（开启 `YAN_BUILD_TOOLS`、`YAN_BUILD_SEMANTIC`、`YAN_ENABLE_MUTATION_TESTS`、`YAN_MCP_SDK_PYTHON`，总注册 `209` 项 = 默认 `191` 项 + 实际变异 `18` 组）：`ctest -E '_mutation$' -j4` **191/191 通过（0 跳过，347.30 s）**，完整日志 `build/20261225-0037-r3/wsl-release-default-ctest.log`。
  - Linux/WSL Debug + ASan/UBSan（定向图片旁置、写锁、离线迁移与 Guest 图片套件）：`ctest -R '^(image_assets|note_write|yan_run_lock|yanfs_migrate_|mcp_note|guest_note_images)' -j4` **26/26 通过（0 跳过，15.67 s）**。
  - Windows 原生 MSVC 19.44（Debug，`/W4 /WX /utf-8`）：默认套件 **94/94 通过（0 跳过，110.79 s）**，完整日志 `build/20261225-0037-r3/win-msvc-default-ctest.log`。
  - 负控核验：6 项定向负控（`NC-1`..`NC-4`、`NC-B1`、`NC-ZERO`）均经重编实测失败在目标 `:FAIL:` / `AssertionError` 原文行上。
- **独立审查轮次**：外部 `dsh` 当前不可用（项目所有者已确认）；按所有者指令由内置独立只读审查子 Agent（会话 `e4aab4e5` 与文档对齐会话 `1960c1eb`）完成 2 轮审查：R1 检出 `B1`（非目录常规文件/FIFO 作为 `import_dir` 时 `ENOTDIR` 误判为 `NOT_FOUND`）与 `B2`（`mkdir` 后 `open`/`fstat` 失败未获 `(st_dev, st_ino)` 时回滚误调 `rmdir`），修复后同一会话 R2 复核 **PASS（0 阻塞项）**；R1 另指出 `0035` 历史遗留项 `N2`（`host/note_write.c` 既有 `copy_image` 未循环处理 `EINTR`/短读写），按 `AGENTS.md` 范围外原则已创建 [Issue #206](https://github.com/YanBo-maker/YanOS/issues/206) 追踪。证据目录：`build/20261225-0037-r3/`。
- **远端精确 head CI 与合入记录**：[PR #205](https://github.com/YanBo-maker/YanOS/pull/205)（精确 head `463070054cd3585a5abab013a3001264714a73ca`，CI Run [`51866695972`](https://github.com/YanBo-maker/YanOS/actions/runs/51866695972)）三平台全绿：`ubuntu-22.04` Release `191/191`（artifact `17880911925`）、Debug+ASan `191/191`（artifact `17880053326`，均含 `yanfs_mutation` 100% 通过与 36 条 4095 性能原始记录 oracle 复核）、`windows-2022` Debug `94/94`（artifact `17878954558`），0 跳过；已合入 `main`（`156b86f201ec516e6688df66cb5b2c46893c9876`）。

### R4 本地实现、回归与独立审查（2026-12-26）

- **源码提交与预算**：代码与测试单条提交 `609c16d`（`0037 R4`，基于 `156b86f`）。非测试生产代码毛新增 `383` 行（净增 `361` 行，`<= 400` 行）：`tools/mcp_image.*` 实现 `yanos_image_list`、`yanos_image_read`、`yanos_image_import` 的 Schema 拼接与执行适配；`tools/yan_mcp.c`、`tools/mcp_protocol.*`、`tools/mcp_worker.*` 接入 `--allow-image`、`--image-import-dir`、`YAN_MCP_DOMAIN_IMAGE = 5`（保留 `2` 为非法域）以及仅对 `YAN_MCP_IMAGE_READ` 放开的 `YAN_MCP_IMAGE_OUTPUT_MAX = 1572864u` 单份 RFC 4648 Base64 响应编码（`serverInfo.version` 保持 `"0035"`，未传 `--allow-image` 时全部 8 种既有开关组合 `tools/list` 原始字节 SHA-256 逐字节不变）。
- **本机实测计数与耗时（冻结树 `609c16da7c93bdac581fa9ccf3f7ae94da41fe39`）**：
  - Linux/WSL Release 全配置（开启 `YAN_BUILD_TOOLS`、`YAN_BUILD_SEMANTIC`、`YAN_ENABLE_MUTATION_TESTS`、`YAN_MCP_SDK_PYTHON`，总注册 `211` 项 = 默认 `193` 项 + 实际变异 `18` 组）：`ctest -E '_mutation$' -j4` **193/193 通过（0 跳过，335.61 s）**，完整日志 `build/20261225-0037-r4/wsl-release-default-ctest.log`。
  - 实际变异检查：`mcp_mutation`（29 个变异体 = 既有 23 + 新增 R4 6 项，含 `baseline`/`no-effect`/`wrong-owner`/`wrong-assertion` 控制）**1/1 通过，29/29 指定 owner 断言杀灭，0 存活（188.77 s）**。
  - Linux/WSL Debug + ASan/UBSan（全套 MCP、图片旁置与 Guest 图片套件）：`ctest -R '^(mcp_protocol|mcp_stdio|mcp_faults|mcp_note_tool|mcp_note|mcp_meta|mcp_note_list|mcp_graph|mcp_graph_sdk|mcp_sdk|mcp_image|mcp_image_sdk|mcp_mutation_gate|image_assets|image_assets_faults|image_assets_integration|guest_note_images)$' -j2` **17/17 通过（0 跳过，零泄漏/零 UB）**；其中官方 `mcp==2.3.0` SDK 验收 `mcp_image_sdk` 同时覆盖 `"2026-07-28"` 与 `"2025-11-25"` 双协议模式、满 `1,048,576` B 图片读写、篡改/缺失检出、同哈希补回 `repaired_asset: true` 与生产 Guest `yanfs_terminal.elf` `images note.txt` 联合核对。
  - Windows 原生 MSVC 19.44（Debug，`/W4 /WX /utf-8`）：默认套件 **94/94 通过（0 跳过，148.84 s）**，完整日志 `build/20261225-0037-r4/win-msvc-default-ctest.log`。
- **独立审查轮次**：外部 `dsh` 当前不可用（项目所有者已确认）；按所有者指令由内置独立只读审查子 Agent（会话 `185e5d04`）完成 2 轮审查：R1 生产 C 代码 0 阻塞项，仅指出测试阻塞项 `B1`（7 种非默认 `allow_image=0` 组合需固化变更前原始字节 SHA-256 与字节前缀断言）及非阻塞项 `N1`–`N4`；补齐全部 8 项变更前原始字节 SHA-256 与前缀断言（并收口 `N1`/`N4`）后，同一会话 R2 复核 **PASS（0 阻塞项）**（`N2`/`N3` 已创建 [Issue #208](https://github.com/YanBo-maker/YanOS/issues/208) 追踪；文档对齐会话 `1960c1eb` 复核 `DOC_ALIGNMENT: PASS`）。证据目录：`build/20261225-0037-r4/`。
- **远端精确 head CI 与合入记录**：[PR #207](https://github.com/YanBo-maker/YanOS/pull/207)（精确 head `a2be1de3259db8902a6399d04ab2594a85031f86`，CI Run [`51875295498`](https://github.com/YanBo-maker/YanOS/actions/runs/51875295498)）三平台全绿：`ubuntu-22.04` Release `193/193`（artifact `17882864115`）、Debug+ASan `193/193`（artifact `17883697684`，均含 `yanfs_mutation` 100% 通过与 36 条 4095 性能原始记录 oracle 复核）、`windows-2022` Debug `94/94`（artifact `17883458395`），0 跳过；已合入 `main`（`81c86bc8e2494d90cc98f18f5d667a4a5b099418`）。
