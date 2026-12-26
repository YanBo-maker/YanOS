# 项目状态

## 当前阶段

0047（曜石黑在线 YanOS 终端、知识体系全息视图与特权指令审批服务）规格已按 [决策 0012](decisions/0012-0047-web-terminal-and-privileges.md) 批准锁定（`Python FastAPI` + `React / TypeScript / Tailwind CSS` 单端口托管于独立 `web/` 目录），R1/R2 后端与特权指令审批服务已本地实现并待 PR-1 CI 核验，正在推进 R3/R4 曜石黑前端与知识体系全息视图；详见 [0047](specs/0047-web-terminal-service.md)。

## 已交付能力

- 0001 项目说明与开发流程。[0001](specs/0001-project-foundation.md)，[PR #1](https://github.com/YanBo-maker/YanOS/pull/1)（5918c0d）
- 0003 Machine、Bus 与 RAM。[0003](specs/0003-machine-bus-ram.md)，[PR #3](https://github.com/YanBo-maker/YanOS/pull/3)（d3649a6）
- 0004 CPU 状态与取指。[0004](specs/0004-cpu-state-fetch.md)，[PR #4](https://github.com/YanBo-maker/YanOS/pull/4)（1496681）
- 0005 ADDI 与单步执行。[0005](specs/0005-addi-step.md)，[PR #5](https://github.com/YanBo-maker/YanOS/pull/5)（01731bf）
- 0006 RV32I 整数计算。[0006](specs/0006-integer-alu.md)，[PR #6](https://github.com/YanBo-maker/YanOS/pull/6)（6fc90d4）
- 0007 条件分支与 JAL/JALR。[0007](specs/0007-control-flow.md)，[PR #7](https://github.com/YanBo-maker/YanOS/pull/7)（d6f71ae）
- 0008 Load / Store。[0008](specs/0008-load-store.md)，[PR #8](https://github.com/YanBo-maker/YanOS/pull/8)（dab770e）
- 0009 M-mode 同步异常。[0009](specs/0009-guest-traps.md)，[PR #9](https://github.com/YanBo-maker/YanOS/pull/9)（7e21bd3）
- 0010 RV32M 乘除。[0010](specs/0010-m-extension.md)，[PR #10](https://github.com/YanBo-maker/YanOS/pull/10)（0bb3c61）
- 0011 架构差分与官方测试验证层。[0011](specs/0011-cpu-validation.md)，[PR #12](https://github.com/YanBo-maker/YanOS/pull/12)（6573081）
- 0012 机器模式中断与 CLINT。[0012](specs/0012-machine-interrupts.md)，[PR #12](https://github.com/YanBo-maker/YanOS/pull/12)（6573081）
- 0013 Guest 启动与统一 trap 环境。[0013](specs/0013-guest-trap-environment.md)，[PR #12](https://github.com/YanBo-maker/YanOS/pull/12)（6573081）
- 0014 Host 传输通道。[0014](specs/0014-host-transport-channel.md)，[PR #13](https://github.com/YanBo-maker/YanOS/pull/13)（03f5b80）
- 0015 UART。[0015](specs/0015-uart-device.md)，[PR #13](https://github.com/YanBo-maker/YanOS/pull/13)（03f5b80）
- 0016 PLIC 电平网关与设备中断线。[0016](specs/0016-plic-gateway-and-irq-lines.md)，[PR #13](https://github.com/YanBo-maker/YanOS/pull/13)（03f5b80）
- 0017 控制台与 `os/` 分层检查器。[0017](specs/0017-console-and-os-layout.md)，[PR #13](https://github.com/YanBo-maker/YanOS/pull/13)（03f5b80）、[PR #176](https://github.com/YanBo-maker/YanOS/pull/176)（553c08a）、[PR #188](https://github.com/YanBo-maker/YanOS/pull/188)（329a225）
- 0018 块请求协议。[0018](specs/0018-block-protocol.md)，[PR #15](https://github.com/YanBo-maker/YanOS/pull/15)（65d22bb）
- 0019 协作式任务运行时。[0019](specs/0019-cooperative-runtime.md)，[PR #15](https://github.com/YanBo-maker/YanOS/pull/15)（65d22bb）
- 0020 持久化块镜像。[0020](specs/0020-persistent-block-image.md)，[PR #16](https://github.com/YanBo-maker/YanOS/pull/16)（dc7f8fe）
- 0021 YanFS 单根目录。[0021](specs/0021-yanfs.md)，[PR #16](https://github.com/YanBo-maker/YanOS/pull/16)（dc7f8fe）
- 0022 Guest 终端文件操作。[0022](specs/0022-terminal-file-operations.md)，[PR #16](https://github.com/YanBo-maker/YanOS/pull/16)（dc7f8fe）
- 0023 多行文本编辑。[0023](specs/0023-multiline-text-editor.md)，[PR #16](https://github.com/YanBo-maker/YanOS/pull/16)（dc7f8fe）
- 0024 重命名与独立复制。[0024](specs/0024-file-rename-copy.md)，[PR #18](https://github.com/YanBo-maker/YanOS/pull/18)（9ab2488）
- 0025 字面检索。[0025](specs/0025-knowledge-search.md)，[PR #20](https://github.com/YanBo-maker/YanOS/pull/20)（9b8a01f）
- 0026 词项搜索与可重建索引。[0026](specs/0026-term-search-index.md)，[PR #22](https://github.com/YanBo-maker/YanOS/pull/22)（c84b2e7）
- 0027 笔记元数据与标签筛选。[0027](specs/0027-note-metadata.md)，[PR #24](https://github.com/YanBo-maker/YanOS/pull/24)（7451c85）
- 0028 知识关系导航。[0028](specs/0028-knowledge-relations.md)，[PR #26](https://github.com/YanBo-maker/YanOS/pull/26)（8349b7d）
- 0029 Host 语义检索。[0029](specs/0029-host-semantic-search.md)，[PR #30](https://github.com/YanBo-maker/YanOS/pull/30)（79fdde6）
- 0030 可核验检索上下文包。[0030](specs/0030-retrieval-context-json.md)，[PR #32](https://github.com/YanBo-maker/YanOS/pull/32)（5170cf0）
- 0031 只读 MCP 检索入口。[0031](specs/0031-mcp-retrieval-tools.md)，[PR #34](https://github.com/YanBo-maker/YanOS/pull/34)（a9a1e9c）
- 0032 具名块与精确正文引用。[0032](specs/0032-block-references.md)，[PR #36](https://github.com/YanBo-maker/YanOS/pull/36)（d8804be）
- 0033 Agent 只读块导航。[0033](specs/0033-block-mcp-navigation.md)，[PR #38](https://github.com/YanBo-maker/YanOS/pull/38)（75e057a）
- 0034 Linux CI 编译并运行 Guest 默认测试。[0034](specs/0034-ci-guest-tests-and-status-archive.md)，[PR #43](https://github.com/YanBo-maker/YanOS/pull/43)（41b83b5）
- 0035 镜像旁锁、原子写与 MCP 写工具（`--allow-write`）。[0035](specs/0035-agent-writable-knowledge.md)、[工具说明](mcp-write-tools.md)，[PR #52](https://github.com/YanBo-maker/YanOS/pull/52)（4af3cfd）、[PR #55](https://github.com/YanBo-maker/YanOS/pull/55)（2921fed）、[PR #85](https://github.com/YanBo-maker/YanOS/pull/85)（3377a50）、[PR #86](https://github.com/YanBo-maker/YanOS/pull/86)（fae32e8）、[PR #87](https://github.com/YanBo-maker/YanOS/pull/87)（0948b94）
- 0036 YanFS v2 多块目录（上限 4095）、按容量 arena 与离线迁移 `yan_migrate`。[0036](specs/0036-yanfs-multi-block-directory.md)，[PR #62](https://github.com/YanBo-maker/YanOS/pull/62)（de0e0c1）、[PR #70](https://github.com/YanBo-maker/YanOS/pull/70)（8b1acb4）、[PR #76](https://github.com/YanBo-maker/YanOS/pull/76)（4c5e0ab）、[PR #80](https://github.com/YanBo-maker/YanOS/pull/80)（abbb151）、[PR #81](https://github.com/YanBo-maker/YanOS/pull/81)（79c8e44）、[PR #82](https://github.com/YanBo-maker/YanOS/pull/82)（26c25fc）、[PR #92](https://github.com/YanBo-maker/YanOS/pull/92)（d28c729）
- 0037 笔记图片旁置存储、Guest `images` 观察与 MCP 图片工具（`--allow-image`）。[0037](specs/0037-note-images.md)，[PR #204](https://github.com/YanBo-maker/YanOS/pull/204)（2201f03）、[PR #205](https://github.com/YanBo-maker/YanOS/pull/205)（156b86f）、[PR #207](https://github.com/YanBo-maker/YanOS/pull/207)（81c86bc）
- 0040 4095 文件性能门禁与局部优化。[0040](specs/0040-4095-file-performance.md)，[PR #93](https://github.com/YanBo-maker/YanOS/pull/93)（552dcde）
- 0041 笔记元数据 MCP 只读工具（`--allow-meta`）。[0041](specs/0041-note-meta-mcp-tool.md)，[PR #109](https://github.com/YanBo-maker/YanOS/pull/109)（b994150）、[PR #113](https://github.com/YanBo-maker/YanOS/pull/113)（21a3d58）
- 0042 持续文档结构检查（`docs_structure`）。[0042](specs/0042-continuous-doc-invariants.md)，[PR #186](https://github.com/YanBo-maker/YanOS/pull/186)（fac6215）
- 0043 性能验收执行归并。[0043](specs/0043-performance-validation-dedup.md)，[PR #189](https://github.com/YanBo-maker/YanOS/pull/189)（148c71f）
- 0044 显式知识图核心与 `yan_graph`。[0044](specs/0044-evidence-knowledge-graph.md)，[PR #193](https://github.com/YanBo-maker/YanOS/pull/193)（ed36131）
- 0045 Agent 只读 MCP 图工具（`--allow-graph`）。[0045](specs/0045-graph-mcp-tools.md)，[PR #196](https://github.com/YanBo-maker/YanOS/pull/196)（69c1706）
- 0046 Agent 只读 MCP 词项与 `tag:` 检索工具（`--allow-term-search`）。[0046](specs/0046-mcp-term-tag-search.md)，[PR #210](https://github.com/YanBo-maker/YanOS/pull/210)（48e3e83）

## 覆盖边界

- 静态与文档门禁只覆盖各脚本声明范围，不替代完整语义证明：`layering_gate.py` 仅扫描 `os/` 单行字面 `#include`（见 [README](../README.md#实现范围)）；`run_yanfs_migrate_symbols.py` 仅核对链接声明与动态导入对应关系；`docs_structure` 仅检查 `STATUS.md` 字节上限与规格索引行数（[0042](specs/0042-continuous-doc-invariants.md)）；`mcp_write_docs` / `mcp_note` 仅核对 [`mcp-write-tools.md`](mcp-write-tools.md) 的两个笔记写工具参考段，其余文档由总审核与独立只读文档审核核对。
- Guest 内存观测限定于默认 RV32 生产终端 ELF 的非递归、无 LTO 独立函数调用形状（内联、尾调用或其他编译形态未验证，Guest 整体 32 MiB 预算保持）。
- 4095 文件性能门禁（[0040](specs/0040-4095-file-performance.md)、[0043](specs/0043-performance-validation-dedup.md)）针对固定短文本夹具执行每项 5000 万 Guest 步门槛（长正文耗时随内容增长）；Windows 仅运行判定器反例 `yanfs_4095_performance_harness`。0036-R8 历史对比（`4c5e0ab` vs `2b82d17`）默认仅运行 `yanfs_r8_parity_harness`，完整重跑由操作员显式执行。
- 平台与 CI 边界（配置见 [`.github/workflows/build.yml`](../.github/workflows/build.yml)）：`yan_mcp`、`yan_semantic`、`yan_graph`、`yan_mkfs`、`yan_migrate`、旁置图片读写与 `<image>.lock` 旁锁仅在 Linux/WSL 运行；Windows 原生构建只验证无这些依赖的 Host 核心与纯 Python 门禁，不提供 `yan_mcp` 或旁锁互斥（[Issue #57](https://github.com/YanBo-maker/YanOS/issues/57)）。Linux CI（Release 与 Debug+ASan）强制禁止 `(Skipped)` 并独立执行 `yanfs_mutation`；完整十八组实际变异按 [CONTRIBUTING.md](../CONTRIBUTING.md#合并前检查清单) 在本机显式执行。
- 外部验证层（NEMU 差分、`riscv-tests`、Sail 签名、ACT4，见 [0011](specs/0011-cpu-validation.md)）与真实语义模型效果脚本 `tests/semantic_model_check.py` 不在默认 CI：依赖缺失时不注册或返回 SKIP（77），不记为通过；NEMU `riscv32` 不含 CSR/trap/中断且 `yan_difftest` 不连 CLINT/PLIC。
- 尚未实现 S/U 模式、`medeleg` / `mideleg`、虚拟内存分页和抢占式调度。YanFS 仍是单根目录连续 extent（v1 63、v2 4095 文件），无断电一致性保证；Host 语义索引上限 8192 段；`yan_migrate` 要求源镜像及 `.assets` 离线稳定且仅接受普通文件与目录。
- `guest_learning_note` 仅在临时双镜像中模拟人工确认（Windows 仅跑 `learning_note_gate`），不能判断项目所有者是否真正理解，也不能保证任意 Agent 遵守确认约束。

## 待定设计

- 后续 RISC-V 指令、特权机制与设备的分阶段支持范围。
- ACT4 自带构建系统、UDB 配置与框架生成 RVMODEL 的接入方式。
- YanFS 的后续格式、事务恢复与层次目录（初版语义由 0021 锁定，多块目录由 0036 扩展）。
- 其余未立项图形界面与自动关系抽取（0047 在线专属终端服务已按 [决策 0012](decisions/0012-0047-web-terminal-and-privileges.md) 立项推进）。
- 项目许可证。

## 下一步

[决策 0001](decisions/0001-roadmap-A-D-B.md)–[0011](decisions/0011-0046-mcp-tag-search.md) 中已立项的 0033–0037、0040–0046 均已合入 `main`（`Implemented`）；当前按 [决策 0012](decisions/0012-0047-web-terminal-and-privileges.md) 推进 [0047](specs/0047-web-terminal-service.md) 在线专属终端服务；C（U-mode / syscall）继续暂缓。

## 历史归档

拆分前的全文与历次阶段归档见 [STATUS-history.md](STATUS-history.md)。此后替换「当前阶段」或从本页移出历史细目时，把旧段落原样追加到该文件末尾。
