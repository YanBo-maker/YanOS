# YanOS

YanOS 是一个用于学习计算机系统的项目，包含 C17 编写的 RISC-V RV32IM 功能模拟器、Guest 协作式运行时与文件系统实验，以及终端笔记、显式知识图与面向 Agent 的本地知识工具。

开发从指令执行逐步推进到设备、异常、中断和持久化存储，保持 Host / Guest 与软硬件边界，每项能力以明确规格和可复现验证交付。当前进度与覆盖边界见 [项目状态](docs/STATUS.md)，全部规格见 [规格索引](docs/specs/README.md)。

## 实现范围

模拟器采用 32 位、小端、单核和 M-mode 配置（`RV32IM_Zicsr`），关注指令执行后的架构状态变化。Guest 程序使用 C 和少量 RISC-V 汇编，经 Bus 访问 RAM 与虚拟设备；Host 与 Guest 分别编译，通过虚拟硬件接口交互。

| 组件 | 范围与参考规格 |
| --- | --- |
| YanCPU | RV32IM 整数与乘除指令、CSR、M-mode 同步异常与中断（[0004](docs/specs/0004-cpu-state-fetch.md)–[0012](docs/specs/0012-machine-interrupts.md)） |
| Yan Machine Platform | Bus、RAM、CLINT、PLIC、UART、Host 传输通道与持久化块镜像（[0003](docs/specs/0003-machine-bus-ram.md)、[0014](docs/specs/0014-host-transport-channel.md)–[0016](docs/specs/0016-plic-gateway-and-irq-lines.md)、[0020](docs/specs/0020-persistent-block-image.md)） |
| YanOS 与 YanFS | Guest trap 环境、控制台驱动、块请求协议、协作式任务运行时（[0013](docs/specs/0013-guest-trap-environment.md)、[0017](docs/specs/0017-console-and-os-layout.md)–[0019](docs/specs/0019-cooperative-runtime.md)）；单根目录连续 extent 文件系统，支持 v1（63 文件）与 v2 多块目录（默认 1023、最多 4095 文件）及离线迁移（[0021](docs/specs/0021-yanfs.md)、[0036](docs/specs/0036-yanfs-multi-block-directory.md)） |
| Guest 终端知识工具 | 文件管理、16 KiB 多行文本编辑、字面与词项检索、版本化元数据头与标签筛选、文件关系、具名块（`@block` / `[[NAME#ID]]`）导航及图片引用（`![[IMG]]` / `images`）观察（[0022](docs/specs/0022-terminal-file-operations.md)–[0028](docs/specs/0028-knowledge-relations.md)、[0032](docs/specs/0032-block-references.md)、[0037](docs/specs/0037-note-images.md)） |
| Host 检索、知识图与 MCP | 旁置向量语义检索与可核验 JSON 上下文包（[0029](docs/specs/0029-host-semantic-search.md)、[0030](docs/specs/0030-retrieval-context-json.md)）、显式概念与命题图（[0044](docs/specs/0044-evidence-knowledge-graph.md)）、旁置图片存储（[0037](docs/specs/0037-note-images.md)），以及 stdio MCP 的向量/词项与标签检索、块导航、元数据、知识图、笔记写入与图片读写工具（[0031](docs/specs/0031-mcp-retrieval-tools.md)、[0033](docs/specs/0033-block-mcp-navigation.md)、[0035](docs/specs/0035-agent-writable-knowledge.md)、[0037](docs/specs/0037-note-images.md)、[0041](docs/specs/0041-note-meta-mcp-tool.md)、[0045](docs/specs/0045-graph-mcp-tools.md)、[0046](docs/specs/0046-mcp-term-tag-search.md)） |

代码按职责分区：Host 侧 `src/` 与 `include/` 负责 CPU、Bus 与设备，`host/` 负责检索核心、知识图、索引与镜像适配，`tools/` 负责 Host CLI 和 MCP 服务；Guest 侧 `os/` 负责驱动、运行时与 YanFS，`apps/` 为生产应用，`tests/` 负责验证。依赖方向为 `apps/` → `os/`，生产应用与 `os/` 不引用 `tests/`。默认的[分层检查器](tests/layering_gate.py)只扫描 `os/` 中的单行字面 `#include` 并按区分大小写的 `tests/` 路径段匹配（反斜杠路径先归一）；反斜杠续行、大小写变体、宏及间接依赖不在检测范围内，单向依赖约束仍须遵守。

S/U 模式、虚拟内存分页、抢占式调度、YanFS 断电恢复与前端界面尚未实现（前端保持预留）。阶段验证记录见各规格的 `VERIFY` 节与[状态历史](docs/STATUS-history.md)。

## 构建与测试

需要支持 C17 的编译器和 CMake 3.21 或更新版本。Windows 可使用 WSL 中的 GCC，或使用 Visual Studio 的 C 工具链运行 Host 核心测试。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug --parallel
ctest --test-dir build -C Debug --output-on-failure
```

`build` 只是构建目录名，可换成任意路径；同一工作树并行开发时建议使用独立目录（如 `build/<任务名>`）隔离缓存，未先运行 `cmake -S . -B <目录>` 配置就直接 `--build` 会报 `could not load cache`。

测试采用 Unity 2.6.1，首次配置自动下载固定版本并校验 SHA-256；仅构建核心库可加 `-DBUILD_TESTING=OFF`。Unix 下 GCC / Clang 构建可加 `-DYAN_ENABLE_SANITIZERS=ON` 启用 ASan / UBSan。

添加 `-DYAN_BUILD_TOOLS=ON` 可构建模拟器与验证工具：`yan_run` 加载 RV32 ELF 并支持步数上限、`tohost` 退出、签名导出和架构状态记录（默认执行路径由 `guest_golden` 基准守护，见 [`tests/guest/golden/README.md`](tests/guest/golden/README.md)）；`yan_difftest` 与外部参考模型逐条比对架构状态；`yan_gen` 生成随机 RV32IM 指令流。

Host 的 `yan_mkfs`、`yan_migrate`、`yan_graph`、`yan_semantic` 和 `yan_mcp` 以及交叉编译的 Guest 目标运行于 Linux/WSL；Windows 原生构建只运行不依赖这些工具的 Host 核心测试与纯 Python 检查器。平台覆盖边界见 [STATUS](docs/STATUS.md#覆盖边界)。

变异检查默认关闭。在 Linux 工具与依赖齐备时添加 `-DYAN_ENABLE_MUTATION_TESTS=ON`，可用 `-E '_mutation$'` 运行默认套件（保留分类器纯门禁与 `guest_console_mutation_gate`），用 `-R '_mutation$'` 运行实际变异组；判据要求见 [开发准则](CONTRIBUTING.md)。NEMU 差分、`riscv-tests`、Sail 签名与 ACT4 为可选外部验证层，通过 `-DYAN_NEMU_REF_SO`、`-DYAN_NEMU_REF_DIR`、`-DYAN_RISCV_TESTS_DIR`、`-DYAN_RISCV_ARCH_TEST_DIR`、`-DYAN_SAIL_BIN` 显式接入，缺失时不注册或返回 SKIP（77），详见 [CPU 验证规格](docs/specs/0011-cpu-validation.md)。

## 使用入口

### 镜像、Guest 终端与离线迁移

Linux/WSL 工具配置提供 `yan_mkfs`，排他创建新 YanFS 镜像（拒绝覆盖已有文件或符号链接）。可选 `--files N` 设定目录容量，`N` 须满足 `64*D - 1`（`D` 为目录块数 `1..64`，即 `63..4095`），省略时默认 `1023`（`D=16`，`--blocks` 至少为 17）；`N=63` 写出 v1，`N>63` 写出 v2。参数与退出码细则见 [0036](docs/specs/0036-yanfs-multi-block-directory.md)。

```sh
cmake -S . -B build/yanfs -DYAN_BUILD_TOOLS=ON
cmake --build build/yanfs --parallel
build/yanfs/yan_mkfs --image new.img --blocks 64
build/yanfs/yan_run --image guest.elf --disk-image new.img
```

Linux/WSL 上，`yan_run --disk-image FILE` 在打开镜像前获取 `<realpath(FILE)>.lock` 排他锁并持有到进程退出；锁冲突时以退出码 5 拒绝启动，不要删除锁文件。Windows 原生 `yan_run` 未接入该旁锁。锁规则见[镜像旁锁说明](docs/mcp-write-tools.md#imagelock)。Filesystem C 接口见 [os/yanfs.h](os/yanfs.h) 与 [os/yanfs_block.h](os/yanfs_block.h)。

安装 RISC-V 交叉编译器后，可构建生产终端应用并通过启动器交互（`BUILD_TESTING=OFF` 亦可构建）：

```sh
cmake -S . -B build/terminal -DYAN_BUILD_TOOLS=ON
cmake --build build/terminal --target yanfs_terminal yan_run yan_mkfs --parallel
build/terminal/yan_mkfs --image terminal.img --blocks 64
python3 tools/yan_shell.py --run build/terminal/yan_run \
  --guest build/terminal/guest-apps/yanfs_terminal.elf --disk-image terminal.img
```

终端按镜像实际目录容量从 Guest 一次性 arena 分配服务表（v1 与最高 4095 文件的 v2 均可挂载），单行命令最多 1023 字节，结束会话须显式输入 `exit`。主要命令族与公开头如下：

- **文件操作**（[0022](docs/specs/0022-terminal-file-operations.md)、[0024](docs/specs/0024-file-rename-copy.md)）：`help`、`ls`、`stat`、`cat`、`create`、`write`、`rm`、`mv`、`cp`、`exit`。`create`/`mv`/`cp` 均不覆盖已有目标；`cat` 保留合法 UTF-8 并转义控制字节与非法字节。入口与驱动见 [apps/yanfs_terminal/main.c](apps/yanfs_terminal/main.c)、[os/shell.h](os/shell.h)、[os/line.h](os/line.h)、[os/terminal.h](os/terminal.h)。
- **多行文本编辑**（[0023](docs/specs/0023-multiline-text-editor.md)、[os/editor.h](os/editor.h)）：`edit NAME` 载入或新建最多 16384 字节的合法 UTF-8 内存草稿；编辑态支持 `a TEXT`、`r N TEXT`、`d N`、`p`，以 `w` 整文件保存或 `q` 取消返回 shell。
- **字面与词项检索**（[0025](docs/specs/0025-knowledge-search.md)、[0026](docs/specs/0026-term-search-index.md)、[os/search.h](os/search.h)、[os/search_terms.h](os/search_terms.h)）：`grep SUBSTR` 按字面字节子串返回匹配行（跳过含 NUL 文件）；`search TERMS...` 做同行词项 AND 排名并返回前 20 条安全摘要，配合 `index status`、`rebuild`、`index clear` 管理 RAM 倒排索引（超容量自动回退全量扫描）。
- **元数据与文件关系**（[0027](docs/specs/0027-note-metadata.md)、[0028](docs/specs/0028-knowledge-relations.md)、[os/note_metadata.h](os/note_metadata.h)、[os/note_relations.h](os/note_relations.h)）：`meta set|tag|link|show|list` 维护文件头部的 `title`、`tag`、日期与链接，`search tag:TAG ...` 先按标签 AND 筛选；`links`、`backlinks`、`related` 只读观察向外链接、反向引用与关联排序。
- **具名块与精确引用**（[0032](docs/specs/0032-block-references.md)、[os/note_blocks.h](os/note_blocks.h)）：正文用 `@block ID` 声明块，用 `[[NAME#ID]]` 引用；`block list`、`block show`、`block refs`、`block backlinks` 查看块范围、原文与前 20 处正反向引用（含总数与断链状态）。
- **笔记图片引用观察**（[0037](docs/specs/0037-note-images.md)、[os/note_images.h](os/note_images.h)）：正文用单行 `![[IMG]]` 引用旁置图片（与 `[[NAME#ID]]` 和 `links` 互不干扰）；`images NAME` 查看前 20 处引用的行号、字节范围、所属具名块及在 `img.index` 中的登记/断链状态。

离线扩容或调整目录容量可使用 `yan_migrate`（需先退出 Guest 并保持源镜像及 `.assets` 稳定）：

```sh
cmake --build build/terminal --target yan_migrate --parallel
build/terminal/yan_migrate --from terminal.img --to expanded.img --files 2047
```

迁移保留文件槽号、名称、原文和 `source_sha256` 库身份，递归复制旁置 `.assets` 普通文件与目录（拒绝符号链接与特殊文件）；已有盘上语义索引在模型与配置不变时可直接复用。接口与边界见 [host/image_migrate.h](host/image_migrate.h) 与 [0036-R7](docs/specs/0036-yanfs-multi-block-directory.md#0036-r7离线迁移库身份不变)。

### Host 语义检索

Linux/WSL 下提供带 CMake package 的 `libcurl` 与 `yyjson`（`0.13.0`）时，可开启 `-DYAN_BUILD_SEMANTIC=ON` 构建 `yan_semantic`：

```sh
cmake -S . -B build/semantic -DBUILD_TESTING=OFF -DYAN_BUILD_SEMANTIC=ON \
  -DCMAKE_PREFIX_PATH="/path/to/curl-prefix;/path/to/yyjson-prefix"
cmake --build build/semantic --target yan_semantic --parallel
build/semantic/yan_semantic rebuild --disk-image notes.img --index notes.index --model model.gguf --runner /path/to/llama-server
build/semantic/yan_semantic search --disk-image notes.img --index notes.index --model model.gguf --runner /path/to/llama-server --query "设备如何叫醒处理器" --format json > context.json
build/semantic/yan_semantic status --disk-image notes.img --index notes.index --model model.gguf --runner /path/to/llama-server
```

运行前须停止使用该镜像的 Guest。旁置索引最多容纳 8192 段（超出报 `LIMIT`），来源或模型身份变化后变为 `STALE`，须显式 `rebuild`。`search --format json` 输出完整命中段、物理行与半开字节范围及四项身份（`source` / `model` / `runner` / `config`）；调用方须先确认退出码为 0 再解析 JSON。接口见 [host/semantic.h](host/semantic.h)，规格见 [0029](docs/specs/0029-host-semantic-search.md) 与 [0030](docs/specs/0030-retrieval-context-json.md)。真实模型效果由操作员显式运行 `python3 -B tests/semantic_model_check.py` 验收，不进入默认 CTest 或普通 CI。

### 概念与命题图（Host）

Linux/WSL 工具配置提供独立的 `yan_graph`（无需模型、CURL、yyjson 或交叉编译器），从具名块内的 `@kg` 显式声明构建概念、别名和类型化命题图，并输出带块出处的 JSON：

```sh
cmake -S . -B build/graph -DBUILD_TESTING=OFF -DYAN_BUILD_TOOLS=ON
cmake --build build/graph --target yan_graph --parallel
build/graph/yan_graph --disk-image notes.img list
build/graph/yan_graph --disk-image notes.img query square
```

笔记内容按项目所有者声明视为已理解知识；无图记录只表示未显式声明，不等于用户不懂。语法、字段与 MCP 查询方式见 [概念与命题图说明](docs/knowledge-graph.md)、[0044](docs/specs/0044-evidence-knowledge-graph.md) 与 [0045](docs/specs/0045-graph-mcp-tools.md)。

### Agent 与 MCP 接入

同一 `-DYAN_BUILD_SEMANTIC=ON` 配置可构建 stdio MCP 服务 `yan_mcp`：

```sh
cmake --build build/semantic --target yan_mcp --parallel
build/semantic/yan_mcp --disk-image /absolute/path/notes.img \
  --index /absolute/path/notes.index --model /absolute/path/embedding.gguf \
  --runner /absolute/path/llama-server
```

四个路径参数必填；只调用块、元数据、知识图、图片、词项检索或写工具时，`--index`、`--model`、`--runner` 可指向尚不存在的文件，不启动推理进程。`serverInfo.version` 固定为 `"0035"`。默认启动暴露六个只读工具（`yanos_search`、`yanos_index_status`、`yanos_block_list`、`yanos_block_read`、`yanos_block_refs`、`yanos_block_backlinks`，见 [0031](docs/specs/0031-mcp-retrieval-tools.md)、[0033](docs/specs/0033-block-mcp-navigation.md)）；五个独立可选开关可按固定顺序追加工具：

- `--allow-meta`：追加只读元数据工具 `yanos_note_meta`、`yanos_note_list`（[0041](docs/specs/0041-note-meta-mcp-tool.md)）；
- `--allow-write`：追加写工具 `yanos_note_create`、`yanos_note_replace`（[0035](docs/specs/0035-agent-writable-knowledge.md)、[写入类 MCP 工具](docs/mcp-write-tools.md)）；
- `--allow-graph`：追加只读知识图工具 `yanos_graph_list`、`yanos_graph_query`（[0045](docs/specs/0045-graph-mcp-tools.md)、[通过 MCP 查询知识图](docs/knowledge-graph.md#通过mcp查询)）；
- `--allow-image`：追加只读图片工具 `yanos_image_list`、`yanos_image_read`（核对 `<realpath(镜像)>.assets/img/<NAME>` 大小与 SHA-256 与 `img.index` 一致后返回单份 Base64 MCP `image` 内容，单条响应上限 1.5 MiB）；与 `--allow-write` 同时开启时再追加受控导入工具 `yanos_image_import`（配合 `--image-import-dir DIR` 从指定平面目录预览/原子导入最多 1 MiB 的 `.png`/`.jpg`/`.jpeg`/`.webp`/`.gif`，含同哈希缺失旁置文件补回，见 [0037](docs/specs/0037-note-images.md)、[host/image_assets.h](host/image_assets.h)）；
- `--allow-term-search`：追加只读词项与标签检索工具 `yanos_term_search`（直接复用 `os/search_terms.*` 无需推理进程执行同行词项 AND 与 `tags` / `tag:TAG` 标签 AND 检索并返回前 20 条安全摘要与 `source_sha256`，见 [0046](docs/specs/0046-mcp-term-tag-search.md)、[tools/mcp_term_search.h](tools/mcp_term_search.h)）。

dsh 客户端的双库配置见 [用 dsh 连接 YanOS 笔记库](docs/dsh-mcp-quickstart.md)。官方 Python SDK 集成验收固定 `mcp==2.3.0`（支持现代协议 `"2026-07-28"` 与 `"2025-11-25"`）：

```python
import asyncio
import json
from mcp import Client
from mcp.client.stdio import StdioServerParameters

async def main():
    target = StdioServerParameters(
        command="/absolute/path/yan_mcp",
        args=["--disk-image", "/absolute/path/notes.img",
              "--index", "/absolute/path/notes.index",
              "--model", "/absolute/path/embedding.gguf",
              "--runner", "/absolute/path/llama-server"])
    async with Client(target, mode="2026-07-28",
                      read_timeout_seconds=150) as client:
        assert client.protocol_version == "2026-07-28"
        result = await client.call_tool(
            "yanos_search", {"query": "设备如何叫醒处理器"})
        value = result.model_dump(by_alias=True, exclude_none=True)
        if value["isError"]:
            raise RuntimeError(value["content"][0]["text"])
        print(json.dumps(value["structuredContent"], ensure_ascii=False))

asyncio.run(main())
```

### 写入笔记

`--allow-write` 默认关闭，不带参数值；关闭时调用写工具名返回 JSON-RPC `-32602`。每个 `yan_mcp` 进程只服务一个 `--disk-image`，普通笔记库与学习笔记库分属两个镜像、各起一个进程（指向同一真实路径时共用同一把 `<realpath(镜像)>.lock` 旁锁）：

```sh
build/semantic/yan_mcp --allow-write \
  --disk-image /absolute/path/notes.img \
  --index /absolute/path/notes.index \
  --model /absolute/path/embedding.gguf \
  --runner /absolute/path/llama-server
build/semantic/yan_mcp --allow-write \
  --disk-image /absolute/path/learning.img \
  --index /absolute/path/learning.index \
  --model /absolute/path/embedding.gguf \
  --runner /absolute/path/llama-server
```

写入采用整份镜像临时副本 `fsync` 后 `rename` 的原子替换，单次最多 16384 字节。调用方先设 `dry_run: true` 预览（获取共享锁），取得当前整库身份 `source_sha256`、将写入的 `text` 和行差异 `diff`。Agent 可以出题、核对、写 `log` 和 `unknown`，把条目移入 `known` 必须在同一会话里得到闫博明确确认。提交前，把预览的 `text` 和 `diff` 展示给闫博，在同一会话里得到明确确认后，才用同一 name、同一 text、预览返回的身份提交。学习与理解程度仍由项目所有者判断。

学习笔记只放在学习镜像，正文约定五个固定具名块：`criteria`、`known`、`unknown`、`untouched`、`log`（`log` 中的 `[[NAME#ID]]` 指向普通笔记库，工具不跨镜像自动解析，见测试夹具 [learning-note.md](tests/learning-note/learning-note.md)、[learning-note-updated.md](tests/learning-note/learning-note-updated.md) 与 [原文夹具](tests/learning-note/notes/)）。来源变化返回 `STALE` 时的重试顺序、锁冲突 `BUSY` 处理及完整 schema 见 [写入类 MCP 工具](docs/mcp-write-tools.md) 与 [镜像旁锁说明](docs/mcp-write-tools.md#imagelock)。Linux/WSL 工具、语义与交叉编译器齐备时，[双库联合验收](tests/guest/run_learning_note.py) 注册为 `guest_learning_note`。

### 大容量性能与历史对比

Linux/WSL 具备 Host C 编译器与 RISC-V 交叉编译器时，可运行 4095 文件性能与确定性门禁（[0040](docs/specs/0040-4095-file-performance.md)、[0043](docs/specs/0043-performance-validation-dedup.md)）：

```sh
cmake -S . -B build/performance -DCMAKE_BUILD_TYPE=Release -DYAN_BUILD_TOOLS=ON
cmake --build build/performance --target yanfs_terminal yan_mkfs --parallel
ctest --test-dir build/performance --no-tests=error --output-on-failure \
  -R '^yanfs_4095_performance(_harness)?$'
```

固定提交（`4c5e0ab` 与 `2b82d17`）的 0036-R8 优化前后完整行为对比可由操作员显式运行 [tests/guest/run_yanfs_r8_parity.py](tests/guest/run_yanfs_r8_parity.py)（默认 CTest 仅运行轻量判据自测 `yanfs_r8_parity_harness`），详见 [0036 VERIFY](docs/specs/0036-yanfs-multi-block-directory.md#verify-执行记录)。

## 开发

开发流程、分支与合并前检查清单见 [开发准则](CONTRIBUTING.md)，团队协作与文档权限见 [AGENTS.md](AGENTS.md)。各阶段规格见 [规格索引](docs/specs/README.md)，路线与架构裁定见 `docs/decisions/`（自 [0001](docs/decisions/0001-roadmap-A-D-B.md) 起编号）。

## 许可证

待选定。
