# 开发准则

每次修改解决一个具体问题。优先保持代码清楚、行为可验证，让读者能够沿着提交历史理解系统的演进。

## 开发流程

任务按 INTENTION → SPEC → IMPLE PLAN → IMPLE → VERIFY 推进。小任务可以简写在同一份记录中。文档与规格的修改分工见 [AGENTS.md](AGENTS.md#文档与规格的修改权)：`README.md`、`docs/STATUS.md`、`docs/STATUS-history.md`、`docs/specs/*` 与 `docs/decisions/*` 只由总审核角色落笔，其他人提交变更请求。

### INTENTION

说明当前问题、使用需求、为何现在需要，以及本次范围。学习需求应落实为可通过实验回答的问题，例如观察一次异常如何改变执行流。未来设想记录在待办中，开发顺序依据实际依赖调整。

### SPEC

定义外部行为、接口、状态、数据格式、错误处理和不变量。涉及 MMIO、CSR 或 ABI 时，给出地址与布局，并附具体例子和验证用例。

RISC-V 行为以官方规范为依据。首次实现前记录规范版本、章节和链接，支持范围随实现进度更新。

### IMPLE PLAN

先列出修改文件、受影响模块、最小实现和测试计划，再开始编码。

### IMPLE

ISA 行为遵循 Spec → Test → Implementation：先写用例并确认预期失败，再实现功能，让测试通过。配套代码与测试组成完整提交。

### VERIFY

对照规格检查行为，运行相关测试和回归检查，记录实际结果、尚未验证的部分及已知限制。审查 CPU / Bus / Device、Host / Guest 和 OS / Hardware 的边界。

用一个实际输入说明执行过程，并给出阅读入口。若验证发现规格存在问题，应记录证据、修订设计后继续实现。

每次项目更新收口与提交前，安排一个独立只读 dsh 对照当前 diff、相关实际源码/接口和测试证据，检查本次文档动作是否跟上更新。阶段交付只做四件事：验证明细写在该阶段规格的「VERIFY 执行记录」并在 PR 描述摘要；`docs/STATUS.md` 只替换「当前阶段」、在「已交付能力」加一行、覆盖边界有变化时改对应条目；替换「当前阶段」时把旧段落原样追加到 `docs/STATUS-history.md`；阶段合入 main 后按 0034 R7 归档 `MONITOR_REPORT.md`。报告逐项列出位置、实际行为、文档原文、遗漏或不符、拟修与依据；相关文档无需修改时说明原因。仅检查文档相互一致或引用旧日志，不算完成对齐审核。STATUS、README、CONTRIBUTING 不再新增各阶段注册数、通过数和耗时。

发现遗漏先停止收口，由总审核按权限修订，再交同一 dsh 会话复核；改变语义仍须项目所有者批准。单阶段只复用一个文档审核会话，开始前设置轮次和重试上限，重试不新建会话，结束关闭，不自动重启归档实验。dsh 不可用时记录原因并保留待审状态，不能跳过或假称通过。

缺输入控制夹具按受测runner声明的文件清单复制，不遍历或复制整个工作区。测试必须用自造输入验证缺文件硬失败及不扫描无关目录，避免将其它任务的动态文件纳入测试。分类器、指定owner/断言和外依赖77控制仍保持原判据。

可选Host语义工具使用`YAN_BUILD_SEMANTIC=ON`及CURL/yyjson的CMake package，常规核心/Guest配置不要求这些依赖。验证必须区分provider关闭的默认回归、fake provider/CLI故障检查与实际生产工具的真实模型效果；记录各自二进制和模型身份、计数、耗时与未覆盖范围。固定小语料Top5结果不作通用质量保证，provider修改后须重建真实工具复验。真实效果脚本`tests/semantic_model_check.py`由操作员显式运行，不注册默认CTest或普通CI；外部依赖缺失77只表示待验，不能以fake通过替代。

## 实现约定

模块扩展遵循 [AGENTS.md](AGENTS.md) 的「实现与 Git」规则：优先独立实现新能力，通过必要的调用与适配接入已有模块；以反复跨越无关模块的修改或持续重复的逻辑作为针对性解耦的依据。

- Host 核心使用 C17；Guest 使用 C 和必要的 RISC-V 汇编。
- 明确定宽整数、字节序、溢出和对齐行为，避免依赖 C 的未定义行为。
- CPU 通过 Bus 访问内存与 MMIO。终端和文件操作由设备或 Host 适配层处理。
- 先验证功能，再依据工作负载和性能测量优化。
- 注释说明设计原因、规范依据和容易误读的边界条件。
- 工具链、构建工具与规范版本在对应任务中确定。

## 分支与审查

采用 [GitHub Flow](https://docs.github.com/en/get-started/using-github/github-flow)：在短期任务分支上开发，通过 Pull Request（PR，合并请求）审查，再合入 `main`。

分支名描述具体任务，例如 `feat/cpu-state`、`fix/jalr-alignment`。一个 PR 对应一个可审查能力，可以包含数条提交。PR 说明问题、最终行为、验证结果和剩余限制。

功能合并前由项目维护者审查。`main` 保持已验证状态，默认以 merge commit 合并，保留有助于理解实现过程的提交。

已发布历史保持稳定，后续修正使用新提交；撤销已共享的变化使用 `git revert`。未发布的个人提交可在审查前整理。处理冲突时保留已有工作。

### 合并前检查清单

清单分两组：**1、2、3、5、6 是提交者自检**，防的是「虚报」——把没验证的说成验证了；**7 是报告时声明**，防的是「漏报」——把已覆盖的说成未覆盖。（第 4 条「文档自洽核对」由总审核角色执行，不在提交者自检范围内。）其中负控必须读 `:FAIL:` 那一行原文，不能只看「测试红了」。假红有三类来源：环境缺件（只构建了部分 target）、构建失败（跑了旧二进制）、前置失败连锁。**共同点是 `FAIL` 出现了但说的不是要验证的事。**

1. 默认套件全绿：`cmake --build build --parallel && ctest --test-dir build --output-on-failure`。若配置已开启变异，用 `ctest --test-dir build -E '_mutation$' --output-on-failure` 运行默认套件，保留默认的 `note_images_mutation_gate`、`note_blocks_mutation_gate`、`mcp_mutation_gate`、`semantic_mutation_gate`、`note_relations_mutation_gate`、`note_metadata_mutation_gate`、`search_terms_mutation_gate`、`search_mutation_gate`、`editor_mutation_gate`、`yanfs_mutation_classifier` 和 `terminal_mutation_gate` 判据负控。这里的 `build` 指当前任务的构建目录：并行开发可在 `build/<目录>` 下各自配置独立缓存；未先 `cmake -S . -B <目录>` 配置就直接 `cmake --build` 会报 `Error: could not load cache`（exit 1）。
2. **测试总数与通过率必须同时报**：跑完默认套件后同时给出通过率和注册总数：
   ```bash
   ctest --test-dir build --no-tests=error -j4 > /tmp/t.log 2>&1
   grep -oE "[0-9]+% tests passed[^)]*" /tmp/t.log
   ctest --test-dir build -N | grep -oE "Total Tests: [0-9]+"
   ```
   防的是：CMake 缓存保留旧选项值，导致部分测试根本没注册。此时输出仍是 `100% tests passed`，只看百分比会误报「无回归」。实测出现过漏掉 `-DYAN_BUILD_SEMANTIC=ON` 使整套 MCP 相关测试未注册、总数明显下降而百分比仍为 100% 的情况；**总数变化是唯一信号**，必须与通过率一起看，并对照本地配置说明这是配置差异而非回退。
3. 变异检查显式跑一次：`cmake -S . -B build -DYAN_BUILD_TOOLS=ON -DYAN_ENABLE_MUTATION_TESTS=ON …` 后运行 `ctest --test-dir build -R '_mutation$'`。开关下实际变异套件在 Linux、工具与依赖齐备时且可选SEMANTIC已开启时是**十八组**：`note_images_mutation`、`note_blocks_mutation`、`mcp_mutation`、`semantic_mutation`、`note_relations_mutation`、`note_metadata_mutation`、`search_terms_mutation`、`search_mutation`、`editor_mutation`、`terminal_mutation`、`yanfs_mutation`、`persistent_block_mutation`、`persistent_combined_mutation`、`guest_console_mutation`、`device_mutation`、`guest_runtime_mutation`、`guest_block_mutation`、`guest_m2a_combined_mutation`；默认十一个 `*_mutation_gate` 检查分类器，不算实际变异组。另有两组 `difftest_mutation` / `difftest_ref_mutation` **只在检出 NEMU 参考模型时注册**，本地缺参考模型时不在名单里。每一组都必须 **0 存活**，而且**检出只认指定owner及具体断言失败**：无关case或同case的无关断言不计检出；完整footer、逐项PASS/FAIL/IGNORE计数与退出码必须一致。timeout、信号死亡（139 等）、sanitizer 报告、fixture abort、构建失败**一律归 harness error，不计检出**（这两条判据是 2026-09-20 两次门禁缺陷换来的：一次是只加一行 `fputs` 的零行为变化变异体被判成检出，一次是纯崩溃与 fixture abort 被计成检出）。**这一步不能省**：变异检查是"测试真的有检测力"的唯一证据，默认不注册只是因为它慢。
   开启上述变异配置后，`guest_console_mutation_gate` 也会随默认套件执行。它包含共享真实判定函数的检查和实际编译控制，不能计为第十二个 puregate，也不能替代十八组实际变异的统一执行。仅缺外部工具链可返回77；缺本地输入必须硬失败。
4. 文档自洽核对：由总审核角色核对状态行、规格索引、计数与链接。
5. **新增或改动被忽略扩展名的工件时，确认它真的能进提交**：判据是 `git add --dry-run <路径>` 是否列出该文件，**不是** `git check-ignore` 的返回码——命中取反规则时它也返回 0。仓库已经踩过一次：golden 基准的 `.jsonl` / `.hex` 被"验证产物不提交"的规则吃掉，基准进不了仓库，测试会在别的机器上静默 SKIP。
6. **合并前先确认分支基底含最新 `main`，再核对 diff 里的文件都由本分支改过**：两条命令查的是相反方向，必须都跑且基底检查先跑。
   ```bash
   # (a) 查「有没有少东西」——必要条件，不是充分条件
   git fetch origin
   git merge-base --is-ancestor origin/main HEAD || echo "BASE STALE: 必须重建，不能直接合并"

   # (b) 查「有没有多东西」
   for f in $(git diff --name-only origin/main HEAD); do
     n=$(git log --oneline origin/main..HEAD -- "$f" | wc -l)
     [ "$n" -eq 0 ] && echo "SUSPECT: $f 出现在 diff 里但本分支没提交过它"
   done
   ```
   (a) 防「基于旧 `main`」：基底过期会让 diff 少掉 main 后来加的东西。(b) 防「静默回退别人的改动」：基底过期时合并会覆盖掉别人已合入的修复，**不冲突、CI 全绿、快进成功**，唯一异常是 diff 里多了本分支没改过的文件——因此「没有冲突」不等于「可以合」。**(a) 不通过时 (b) 的结果没有意义。**
   **(a) 失败不等于分支有害**：落后 1 个提交也会失败；它只表示**不能直接合并，必须重建**。它是必要条件，不是充分条件。
   **这条本身就是「没输出可能是没问题，也可能是检查没运行」的实例**：作者首次实测 (b) 时输出为空、`[ -eq 0 ]` 报 `integer expression expected`，SUSPECT 永不打印——看起来像「检查通过」，实际是检查静默失效（真因是测试脚本里 `$()` 嵌套导致引号被吃，不是命令本身）。改写后必须实测能命中已知的坏样本，才算这条检查存在。
7. **报「未验证」前先查 CI 是否已覆盖**：
   ```bash
   gh api repos/YanBo-maker/YanOS/actions/runs/<run_id>/jobs \
     --jq '.jobs[] | "\(.name) = \(.conclusion)"'
   ```
   必须用 `gh api` 而不是 `gh pr checks`——后者有缓存，出现过 CI 早已 success 而 CLI 仍显示 pending 的情况，据此判断会误报「卡住」。
   防的是**系统性低估覆盖**：人容易在 CI 出结果前写「未验证」，然后忘了回来改。把 CI 已覆盖的项留在「未验证」清单里，会让读者以为风险敞着；更糟的是，**同一份清单里若混着真正敞着的风险，就分不出轻重**。报「未验证」前逐项查一次 CI，只有确实没有任务覆盖的才留在这个清单里。

### 提交前总审核检查清单

由总审核角色在**每次提交前**逐条执行并留下结论；勾不动的条目要先修文档再提交。每一项都注明依据，避免"靠记性"。

- [ ] **1 文档自洽**：状态行、规格索引、计数（套件数 / 用例数 / 规格数）、链接、行号引用，以及"已完成 / 进行中 / 待裁定"三类口径，全部与**本轮实测**一致，并有独立只读 dsh 对当前更新与文档的对齐报告；遗漏经总审核修订后由同一会话复核，无需改的相关文档注明原因，dsh 不可用则本项待审。（依据：`AGENTS.md`「文档与规格的修改权」。）
- [ ] **2 历史结论未被误改**：历史阶段规格的结论仍在、被取代的段落仍保留原文并带取代标注。（依据：`AGENTS.md`「文档与规格的修改权」中的历史阶段规格保留规则；0005–0008 的标记与 0012 的取代标注。）
- [ ] **3 STATUS 按三处更新**：替换「当前阶段」；在「已交付能力」加一行；覆盖边界有变化时改对应条目。开始新阶段并替换「当前阶段」时，旧段落原样追加到 `docs/STATUS-history.md` 末尾。阶段验证明细（注册数、通过数、耗时、审核轮次、证据路径）只写在该阶段规格的「VERIFY 执行记录」，并在 PR 描述里摘要；不写入 STATUS、README 或 CONTRIBUTING。锁定规格的改动仍须能指向项目所有者的批准；「规格锁定后被修正」的历史说明留在 `docs/STATUS-history.md`。（依据：0034 R9；`AGENTS.md`「文档与规格的修改权」。）
- [ ] **4 阶段合入 main 后归档 MONITOR_REPORT**：按 0034 R7 将仓库根 `MONITOR_REPORT.md` 原样复制到仓库外 `E:\YanOS-archive\monitor\`（文件名带日期时间，不覆盖已有归档），SHA-256 与归档前一致后再把原文件重置为通道说明头。不删除该文件，不为归档新增 Git 跟踪文件。未核实的结论不得进入 `README.md`、`docs/STATUS.md` 或规格；`mut-*` / `*-mutation*` 或仓库外副本的失败日志是变异判据，不是回归结论。（依据：0034 R7、R9；`AGENTS.md`「外部监控通道」。）
- [ ] **5 计数现测**：写入规格 `VERIFY 执行记录` 与 PR 描述的默认套件数、变异开关下的套件数及耗时，都要**当场跑一遍再写**，不得沿用旧数字。（依据：2026-09-20 的事故——`CONTRIBUTING` 里的 25 / 27 在 M2a 注册两个套件后就过期了。）
- [ ] **6 门禁判据纪律**：变异检查只认断言失败；timeout / 信号 / sanitizer / 构建失败归 harness error；**"存活 0"只有在门禁本身被复验过之后才可引用**。负控红了要读 `:FAIL:` 那一行原文，确认失败原因对应的是被变异的那个断言，而不是别的。假红有三类来源：环境缺件（只构建了部分 target）、构建失败（跑的是上一次的旧二进制）、前置失败连锁；共同点是 `FAIL` 出现了，但说的不是要验证的事。（依据：本轮两次门禁缺陷 + 门禁复验记录；2026-11-01 编译失败后跑旧二进制导致误判「测试是坏的」。）
- [ ] **7 `SKIP 77` 的语义**：`SKIP_RETURN_CODE 77` 不得由"被测实现 / 测试程序 / 基线缺失"可达，只能表示缺仓库外依赖（工具链、Unity、参考模型）。移动被测文件后必须硬失败。（依据：实测把 `os/block.c` 移走后两个脚本退 77、CTest 报"100% passed"；该洞自 M1 起存在。）
- [ ] **8 提交切分**：`git status` 每一项恰好归属一条提交、文档与其所述改动**同批**（不留"代码在第 5 条、文档在第 10 条"的中间态）、每条提交都不让树变红。（依据：`CONTRIBUTING.md`「提交粒度」与 `AGENTS.md`「在短期任务分支开发…配套实现与测试一起验证」。）
- [ ] **9 越权检查**：本轮是否有 Agent 改了不属于它的文件；未经审核的文档改动按「未记录的行为变化」出裁定（保留 / 回退 / 改写）。（依据：`AGENTS.md`「文档与规格的修改权」中的未经审核改动裁定规则；2026-09-20 批次 B 的先例。）

## 提交粒度

一条提交对应一个逻辑变化，能够独立审查和回退。新功能与配套测试一起提交，无关重构和格式调整另行提交。

例如，实现 ADDI 的提交应包含指令行为及负立即数、回绕等边界测试。头文件、实现和测试可以属于同一提交。

规格驱动实现按 R 组提交并带 `00NN Rx:` 前缀（见 [AGENTS.md](AGENTS.md#spec-driven-impl)）；通用或轻量修改标题可采用 `类型(范围): 中文说明`，范围可省略：

```text
docs(spec): 定义 CPU 初始状态与不变量
feat(cpu): 添加寄存器状态并验证 x0 不可修改
feat(memory): 添加 RAM 字节读写与边界检查
feat(cpu): 实现 ADDI 并覆盖负立即数和回绕
```

常用类型包括 `docs`、`feat`、`fix`、`test`、`refactor`、`build`、`ci` 和 `chore`。复杂修改在正文中说明原因、行为变化和验证结果。

提交前检查工作区与暂存差异，只纳入当前任务的修改。运行 `git diff --cached --check` 及相关验证，确认生成文件和运行数据已排除。

## 测试与版本

文档修改检查链接、内容一致性和差异。构建与测试通过 CMake / CTest 复现，并由 GitHub Actions（[`.github/workflows/build.yml`](.github/workflows/build.yml)）持续运行。测试重点覆盖外部行为、边界条件和关键不变量。

达到明确的阶段验收目标后再创建版本标签。构建命令与验证方式随对应能力一同记录。
