# 项目状态

当前分支：[0033 Agent的只读块导航](specs/0033-block-mcp-navigation.md)已实现并完成本机验证。整体方案于2026-10-19获项目所有者批准：在既有MCP入口增加四个块工具，支持有来源核验的64KiB分页；旧搜索结果保持。D修正及旧控制台门禁修正已分别通过独立技术复核。文档与总审核材料随交付审查提供；0033尚未合入main，维护者合入批准与学习理解分别由项目所有者判断。0032及以下记录保留各自阶段范围，不能用旧回归代替0033验收。

0033功能验收：官方SDK三模式调用四个块工具、Guest/Host同镜像验收、故障套件25项、MCP实际23缺陷及8个缺本地输入硬失败控制均通过。关闭测试的五个生产目标与块工具探针已通过；生产SDK未直接覆盖块BUSY/取消，该行为由原生与故障套件验证。先前默认Release119/119、ASan/UBSan119/119、Windows70/70，以及统一17组487.25秒均保留其输入与执行范围；其中旧console将超时及trap误计为检出，不能据该17组运行结果签署最终检测力通过。

0033门禁修正：`run_console.sh` 只以指定场景的具体Guest检查、读写次数合同或输出比较作为检出；超时、trap、Host错误、信号、sanitizer及构建失败优先归测试故障。实际脚本和门禁共用同一个Bash判定函数，移除独立复刻的Python分类器。独立dsh复核三组通过（125.42秒）：健康基线11/11、十缺陷10检出/0存活/0测试故障，以及无行为变化、真实trap/挂起、构建失败与错误判据敏感性控制；生产 `os/console.c` 未改变。新增门禁包含实际编译，仅在变异配置开启时注册，不能称为puregate。

0033修后完整验证：Release默认120/120（332.58秒）、ASan/UBSan默认119/119（247.51秒）、统一实际变异17/17（454.95秒）通过，均零失败、零跳过，三次执行各自305项输入起止一致。Release注册137项=120默认+17实际，默认中有10个puregate及1个含实际编译的console门禁；ASan变异关闭，注册119项、不含该console门禁。Windows重新配置和编译通过，注册仍70项；此前完整70/70（70.58秒）保留原执行范围，不声称本次重新执行。实测耗时不构成性能保证。

0033单文件后验：上述完整执行后，仅console门禁创建临时目录的一行改用系统临时目录，消除对源码内 `build/` 的依赖；Host/Guest生产代码未变。干净源码副本在没有源码内构建目录、仅缺外部编译器时已正确返回77，修后受影响门禁1/1通过（133.03秒）。此项与前述完整回归分别记录，不声称修后又完整执行120项；原十缺陷与判据负控均包含在该门禁中。

0033文档范围：已对照38份项目文档并整理17项历史机械修正，保留旧阶段结论及后续取代说明；历史测试未逐条重放。独立dsh文档初审提出README遗漏新console门禁，已由总审核补齐，并交同一审查者作最终对齐复核。新模块优先及必要适配的开发规则由项目所有者直接批准，已写入AGENTS并由CONTRIBUTING引用。文档审核、总审核和维护者合入审查分别记录，不能用局部测试报告代替阶段审查。

当前已交付：[0032 具名块与精确正文引用](specs/0032-block-references.md)，项目所有者已明确“认可整体方案，形成规格并继续实现”。

- 规格：文件内ID、单marker范围、精确引用、四命令、文本/错误域、64块/top20及兼容边界整体已批准；工程条款于2026-10-18 03:38:42 +08:00标记Spec Lock；独立第1轮F1–F3同批修订及复核通过，exact规格九审完成，已提交2f1d07cd。
- 实现：纯格式、只读YanFS服务、shell block族及生产app绑定已编写；CMake原生目标定向与生产OFF构建通过。新Guest健康/故障/API及完整默认、统一实际变异已执行通过；独立第3轮恢复完成集成技术审核；第4轮精确树冻结对齐及F4-D1修后复核已通过；9b59954精确树九项总审已通过，功能提交11b0c247及交付文档b58432b已随PR #36获批合入main（d8804be），不改变旧元数据头、三关系命令、编辑语义、0030或MCP schema。
- 验证：当前完整默认Release114/114（111.66 s）、ASan/UBSan114/114（172.64 s）、Windows70/70（67.44 s），0失败、0SKIP；新Guest健康6组、RV32 API和故障43项通过。新块实际26项已检出，统一17实际组17/17（322.77 s）零失败、零SKIP通过。资源实测见阶段记录；独立第3轮恢复完成并正式PASS；第4轮精确树冻结对齐及F4-D1修后复核已通过；9b59954精确树九审通过；功能head11b0c247对应三项远端默认CI已通过，配置范围见下方Git记录；项目所有者已批准PR #36合入main，最终head b58432b三项远端默认CI亦已通过；原额度中断保留历史。
- 用户审查：整体方案及PR #36交付合入已获项目所有者明确批准，学习理解仍由项目所有者判断。

### 0032 第1轮工程澄清与锁定（2026-10-18，历史阶段）

整体方案批准日期2026-10-17保留；独立第1轮完整清单仅F1–F3，当前同批修订并于2026-10-18 03:38:42 +08:00标记锁定，修后独立审核及exact九审仍待，原143a09草案树不提交。F1原公共责任未声明首次零初始化→service/parser/text对象首次init前由caller零初始化，结果holder不泛化；依据既有relation/editor生命周期。F2原“输出失败无OK/不发成功回执”→检测失败后不继续回执/文件I/O；terminal putc可能接受最后byte后postcheck失败，已交付前缀可能含完整OK，但shell/app必须fatal、不得健康成功，沿0028及现terminal实现。F3原致命FS名单漏UNSUPPORTED→补CORRUPT/UNSUPPORTED沿旧shell一致映射。三项只钉清既有工程契约，无新增能力或所有者新裁定；尚无0032实现、测试、预算或通过结论。

### 0032 局部实施与定向验证（2026-10-18，历史阶段）

规格提交`2f1d07cd5097a91e4ecb95dd95257addeda4f708`的树与24e4f21锁定准审树相同，第1轮F1–F3及规格九审已完成。上节“修后待审/尚无实现测试”的文字保留锁定时点历史，当前进展由本节取代，批准与锁定时间不改。

纯格式角色只编写`os/note_blocks_format.h/.c`及`tests/test_note_blocks_format.c`。真正编译stub的原生RED为25 Tests/25 Failures/0 Ignored，strict C17 GREEN及ASan分别25/25，见`build/block-format-{red,green,asan}-20261018.log`。Host尺寸`block-format-size-20261018.log`为parser3536B、text validator16B；`block-format-stack.su`最大单帧80B，非RV32或完整调用链/中断栈峰值，也不证明总静态<=2MiB。

Root编写`os/note_blocks.h/.c`与`tests/test_note_blocks.c`，借FS经公开API做预检/结构/目标状态与流式show。实际编译stub RED为14 Tests/13 Failures/0 Ignored、direct binary退出1，随后strict C17 GREEN为14/14，见`build/block-service-{red,green}-20261018.log`；首次返回码桥接错误不作RED判据。该14例strict结果保留具名历史。随后加入show晚IO前缀/STOPPED/protocol三例，ASan/UBSan17/17通过，见`build/block-service-asan-20261018.log`。首轮新增故障检查2失败是夹具把byte9起4096字节逻辑读取误计成一个物理块，实际跨两块；修正注入位置after3后通过，未迁就夹具改变服务逻辑。

服务随后为RV32移除hosted string.h，改用memory.h与有界32字节名称比较；上述17例ASan日志早于这项最小移植修正，当前源由独立6项FS边界strict ASan/UBSan探针复核通过，完整定向仍待Root当前构建绑定。独立格式探针1005输入/4020分块比较及这6项证据见`build/block-independent-implementation-probes-20261018.log`；只作本轮局部核查，不表示冻结树全验。

CMake已声明共享yan_search_text、yan_blocks_format/yan_blocks及format/service/shell三native测试目标，当前重新配置/编译及实际注册数尚待核实；shell仅compiled stub和8项tests-first准备，未称实现。纯格式角色复用为实际变异harness实施，不冒独立审核。Guest/故障、全量默认、实际变异、Host/RV32总预算、最终全文冻结审核及CI/交付仍待，旧0031统计不冒当前0032验收。

### 0032 集成定向、检测力与资源阶段（2026-10-18，历史阶段）

shell/app已实施，新块上下文静态注入，block族调用公开只读服务；初始化失败使用BLOCK_INIT/应用原因码23，不改旧原因码。CMake定向当前ASan三套件3/3（0.11 s），用例数分别25/17/9，见`build/block-native-current-asan-20261018.log`。Windows/MSVC三native加新增mutation puregate4/4（5.10 s），见`block-windows-native-20261018.log`。旧Guest gate3/3（13.610 s）见`block-old-guest-gate-20261018.log`，只是既有验证入口兼容，不是新Guest功能验收。

新增块实际变异独立组26/26指定suite/owner/assertion检出，baseline与实际负控通过、0存活/0harness（25.901 s），见`build/block-mutation-final-20261018.log`；这是新组定向证据，统一全17实际组尚未执行。BUILD_TESTING OFF且TOOLS/SEMANTIC ON构建yanfs_terminal、yan_run、yan_mkfs、yan_semantic、yan_mcp五目标成功，见`block-off-build-20261018.log`；仅构建成功，不称新健康场景已跑。

`build/block-resources-20261018.log`当前Host/RV32块context为26440/26424B，均<=64KiB；规格所列index/note/shell/relation/block五context合计1645568/1645488B，低于2MiB，该合计不包含程序全部对象或任务栈。生产ELF text108932/data40/bss1735792B。RV32格式/service/shell/app最大单函数帧分别64/192/256/240B，ISR汇编frame80B；这些是各自测量，不是完整调用链或ISR嵌套栈峰值证明。早期Host格式80B单帧与当前RV3264B分别保留范围，不能混算。

两实施/独立角色本轮因账户usage limit中断，Root接手未完部分；原独立第3轮只有中途暂无阻塞消息，没有正式PASS，不新建或反复重试规避额度。前一轮局部源码审核与探针证据保留，不能替代当前集成或最终冻结树审核。新Guest健康/故障/API、全量默认、统一17实际组、最终独立对齐及exact九项仍待；没有远端CI或所有者交付合入批准。上述早期“shell stub/CMake配置待/新增actual未验”保持阶段历史，由本节更新当前进度。

### 0032 当前集成默认回归与Guest范围（2026-10-18）

31份源码/测试/CMake输入快照`build/block-integration-source-freeze-20261018.json`已与当前文件逐项SHA核对一致。Root接手未完成的新Guest脚本和独立Python oracle后，真实生产健康6组通过（5.220 s，`block-guest-development-20261018.log`）：基本/旧关系、跨块及大文本、格式/文本错误、top20/晚坏结构、ASCII反链/完整计数/二进制skip、编辑/重启/mv/cp/重建；通过仅限这些固定夹具，不表示任意笔记性能或全面语法枚举。

RV32 API要求实际导出tohost地址的4字节值1及NOTE_BLOCKS_API_PASS，具名检查码2–36共35项，含真实callback BUSY/STOPPED、wrap/别名/无I/O及summary保持，见`block-api-development-20261018.log`。新Guest gate4/4（15.535 s）另核分类/独立literal oracle/缺输入硬1与外部77；不把puregate计作实际变异组。

`block-fault-development-20261018.log`为43项（18.465 s）：4健康基线、38读I/O/协议/TX注入、1真实链接wrapper BLOCK_INIT启动失败。读失败绑定response_count及致命码/零写盘；show晚流读故障可有前缀但无成功回执；TX检查精确已接受字节前缀，末回执字节postcheck失败可已包含OK，仍致命且无后续读取。IO请求选择只在私有driver副本注入唯一seam，复用既有fail_next，不改production逻辑。

启动wrapper首次遇验收fixture不一致：Python已知最高reason23，C hostdriver仍为22而误归harness；同步C上界23后43项通过，未知24仍harness。此为验收修正，不是产品错误或变异检出，不能写成最终默认失败。共享driver的23更新纳本次输入，私有IO seam不入生产。

完整默认Release114/114（111.66 s）、ASan/UBSan114/114（172.64 s）、Windows70/70（67.44 s），均0失败、0SKIP；日志`build/block-{release,asan,windows}-default-20261018.log`及各自已保存LastTest副本。计数为该配置实际执行组数，不将25/17/9原生用例或6/43场景混作组。新增实际26/26及资源/OFF证据保留上节；统一实际17/17（322.77 s）零失败/零SKIP通过，见`build/block-actual-all-20261018.log`及另存`block-actual-all-LastTest-20261018.log`。其中新块组26个指定suite/owner/assertion及实际负控通过，CTest耗时14.94 s；先前单组25.901 s保留其独立执行范围，不能相加作统一耗时。31输入后验SHA仍全一致。新活动定义17实际/10pure按已生成名单核，现存三份注册JSON分别实得：Release131总/114默认/17实际/10puregate；ASan114总/114默认/0实际/10puregate（mutation OFF）；Windows70总/70默认/0实际/9puregate。文件为`build/block-{release,asan,windows}-registered-20261018.json`，注册查询不算新回归或由一配置推算其它配置。

总审核本轮已核当前源码/API/脚本和具名日志，原中断第3轮由同角色恢复完成，正式集成技术审核PASS见下节；第4轮精确树冻结对齐及唯一机械finding修后复核已正式通过，见本轮记录。全局结构错误/文本资格和原文范围、late IO/输出前缀以及新旧reason边界已逐处核，当前未发现新的可复现production阻塞。程序和测试继续以该冻结输入为准；此处提交前待审时点由下方Git记录取代，此前交付合入待批时点由下方合入记录取代。旧阶段“新Guest/full待”由本节具名结果更新。

### 0032 第3轮恢复完成与注册核对（2026-10-18）

原独立角色在同会话、原预算内恢复被中断的第3主轮，正式报告续节`build/block-independent-implementation-review-20261018.md`确认集成技术审核PASS、无阻塞源码或验证框架finding；31份冻结输入逐项SHA仍一致。原usage中断及当时“无正式PASS”文字保持历史，其当前状态由本节更新，不另算审核轮或把实现者自查当独立审核。

该角色实际自造当前shell/service strict C17+ASan/UBSan探针7/7（包括uint64边界、UTF8/CRLF跨块、TX已发完整OK仍fatal、late IO前缀、双向alias与旧help），并独立执行新增mutation gate9/9、Guest gate4/4通过。探针早期编译/夹具问题保留其报告，不作产品缺陷或额外回归组；这些补充也不取代第4轮冻结树审核。

一次完整机械请求仅D1/D2：原“注册总数无查询”→分别读取Release131/ASan114/Windows70三JSON及各default/actual/pure配置；原“第3轮中断无PASS/独立集成待”→本轮恢复完成PASS。源码、测试、锁定语义、历史测量无变。本节记录第4轮前的状态；独立与九项总审、功能提交/PR/真实CI的当前状态见下方Git记录，此前交付合入待批时点由下方合入记录取代。

### 0032 第4轮主体对齐与机械修订（2026-10-18）

原独立角色第4轮已完成当前实现、接口、测试证据和全文读者文档核对，完整finding清单仅F4-D1：0032 VERIFY表后导语仍把已记录的完整默认/实际组、耗时与覆盖边界写为待后续记录。现改为指向下方具名阶段记录，保留验证矩阵作为验收要求，不宣称任意组合已穷尽。其余源码、API与证据无新增finding；批准行为、历史测量和原额度中断记录不改。

修订冻结时点，旧45cb树不作最终提交准许，新精确树复核与九项仍待。此待审时点保持历史，现由正式第4轮报告取代：同一独立角色对20ef7267a768d6e7edf4bb68465e4a99de0babb3完成精确对齐PASS，F4-D1关闭、无剩余finding，31工作文件及暂存blob与实测输入一致。独立集成与冻结对齐均已完成，报告为`build/block-independent-final-review-20261018.md`。该段保留提交前待审时点；随后9b59954精确树九项总审已签通过，实现提交、PR及对应功能head远端CI记录见下节，此前交付合入待批时点由下方合入记录取代。

### 0032 功能提交、PR与远端默认CI（2026-10-18）

独立第3轮集成、第4轮冻结对齐及F4-D1同轮复核已完成，提交候选9b59954e164da6e8e79c162b4375fbff30defcd2精确九项总审通过；旧45cb不恢复准许。功能提交`11b0c247a5f889ca84dad9dca0e60b6e6da644ee`树与9b59954相同，前置规格提交2f1d07cd保留，已推送并建立[PR #36](https://github.com/YanBo-maker/YanOS/pull/36)。此前冻结时点“九审/提交/PR/CI待”保留历史，当前状态由本节更新。

功能head11b0c247对应[Actions run39106840403](https://github.com/YanBo-maker/YanOS/actions/runs/39106840403)已completed/success：Linux Release、Linux Debug ASan/UBSan、Windows Debug三项均success。工作流采用默认TOOLS/SEMANTIC OFF，不包含本机工具开启的114组配置、Guest场景、实际变异或真实模型验收；没有以远端结果替代上述本机证据，也不预写后续文档提交的CI。该段保留PR开放时点；现在PR #36已获批准合入main，见下方合入记录；学习理解仍由项目所有者判断。

### 0032 所有者批准与主线合入（2026-10-18）

项目所有者明确批准PR #36按merge commit合入，实际于2026-10-18 21:36:18 +08:00完成，merge为`d8804be603e81a06b694c306dfa503577c6b4445`。双亲为6d439b1与最终交付head b58432b；合并树c4bec3d74612a418008cb122b7549dd9ec204f92严格等于已审b58432b树，规格2f1d07cd、功能11b0c247、交付文档b58432b阶段提交保留。本节取代此前未合入/待维护者批准的当前状态，原冻结待审与失败/修复历史不改。

原功能head11b0c247的run39106840403和最终交付head b58432b的[run39131852442](https://github.com/YanBo-maker/YanOS/actions/runs/39131852442)分别三项success；均为远端默认TOOLS/SEMANTIC OFF配置，与本机114/114/70默认及17实际组分列。这里不声称新merge提交的CI已完成。0032已交付main供阅读运行；学习理解由项目所有者判断，下一能力另行对齐。

已交付基线：[0031 面向Agent的只读MCP检索工具](specs/0031-mcp-retrieval-tools.md)，项目所有者于2026-10-17明确批准PR #34按merge commit合入main，合并提交a9a1e9c。

- 规格：现代2026-07-28与legacy2025-11-25 stdio、两只读工具及schema、单任务/取消/owned生命周期已通过独立只读第2轮与同轮规范澄清复核，于2026-10-17 14:51:25 +08:00锁定，规格提交06463a3保留。
- 实现：生产yan_mcp、协议校验、工具adapter与单任务/owned回收已编写，复用semantic证据C API；回答由Agent/harness生成，无生成模型或云API。独立第3轮I1–I6生产问题已复核关闭，I7测试桥已修复；提交前发现I8继承SIGCHLD忽略及控制信号阻塞问题，现已初始化本服务的信号状态，修后完整回归及统一实际变异通过，原独立角色必要复核与新树九项总审已完成，功能提交4452e11已随PR #34获批合入main；旧树18b038准许不恢复。
- 验证：I8修后完整Release106/106（83.83 s）、ASan/UBSan106/106（126.47 s），统一实际16/16（285.08 s，-j3）通过，均0失败、0SKIP；MCP15个指定缺陷及负控通过，当前原生14例、wire19场景、fault13例、puregate6项。Windows编译输入未变，旧65/65（45.68 s）保留其原配置范围。新生产官方SDK2.3.0三实际协议模式及真实两查询/40出处复验通过；旧13缺陷/12故障及旧回归结果保留历史。功能4452e11对应远端CI三项通过，配置范围见下方交付记录；项目所有者已批准交付与合入，学习理解仍由其判断。
- 用户审查：整体方案及PR #34按merge commit交付合入均已明确批准；理解程度由项目所有者判断。

### 0031 历史阶段：实施与定向验证（2026-10-17）

规格提交`06463a34`锁定整体行为。`tools/mcp_protocol.h/.c`负责有界消息、两era与响应，`mcp_worker.h/.c`复用既有语义C API，`yan_mcp.c`提供非阻塞stdio和owned进程管理；CMake在可选SEMANTIC配置提供生产yan_mcp目标。BUILD_TESTING OFF目标构建成功见`build/search-mcp-production-build.log`，不等同完整功能或真实模型验收。

`build/search-mcp-native-red.log`最初10例均语义失败，随后`search-mcp-native-green.log`原生CTest1/1通过。`search-mcp-review-fixes.log`修后原生/stdio/fault/puregate4/4（20.34 s）通过。首轮修复验证曾3/4，因clock hook未命中属于harness；改为link --wrap=poll后复跑，不把未注入当通过。独立第3轮检查I1–I6后的实现复核尚待：已知metadata字段形状、deadline写前检查、收养后代重扫与pipe关闭错误均按锁定契约补齐，不改变工具行为。

锁定后的工程细化：原owned回收条款要求subreaper确认并回收本请求后代；现明确Linux实现以`/proc/thread-self/children`确认adopted child，发现owned child后重扫到稳定空，读取或关闭失败进入fatal清理并重试，不再正常接收任务、释放BUSY或假称成功。依据`yan_mcp.c`的reap_descendants/finish_task路径，保持原所有权和失败不发布契约，未改变已批准行为。

官方`mcp==2.3.0`实际生产SDK复验日志`build/search-mcp-sdk-production-final.log`分别记录modern pin=2026-07-28、legacy=2025-11-25、auto=2026-07-28，并在每种模式通过两工具、INVALID、取消后重用与active close/后代回收。SDK实际版本断言防止全部静默落到legacy；依赖只在独立调用方环境，不改系统或harness全局配置。

实际变异首轮因Unity footer缺separator判harness，修formatter后旧12缺陷清单专项通过，CTest1/1（99.47 s）见`build/search-mcp-actual.log`；最终加入deadline expired-write的清单仍待完整执行，不把旧专项写成最终实际组全绿。完整默认回归、最终变异、生产真实模型、冻结树独立对齐及九项总审核待本轮证据收齐；旧0030统计保持历史。

### 0031 历史阶段：首轮回归与检测桥边界（2026-10-17）

`build/search-mcp-release-final.log`、`search-mcp-asan-final.log`和`mcp-windows-final.log`记录上述默认回归。细项引用另存的`build/mcp-asan-bridge-LastTest.log`：原生14例、reply分配失败32点（只list/status-success/tool-error三mode）、stdio19场景、故障12例及puregate6控制。初期stdio18场景是此前阶段范围，I7后扩至19；计数单位分开，不声称所有分配路径覆盖。Release默认明细副本已仅剩header/footer，不能作为这些细项的证据；其完整106组汇总仍以原执行stdout日志为准。只读注册快照当前122总计=106默认+16实际组，含9个默认puregate；新四个默认测试与mcp_mutation均在可选Linux配置，Windows65不等同Linux覆盖。

统一实际首轮`build/search-mcp-all-actual-final.log`为15组通过、1组失败（322.48 s），失败mcp_mutation中的expired-write未由指定断言干净检出，归harness。随后独立第3轮发现I7：Wire.close丢弃stderr会使owner断言与sanitizer并存时误归owner-fail，须保留sanitizer最高harness优先级。测试桥修复与相关专项已通过，最终13缺陷清单及统一实际组复验终局尚待；旧12缺陷的当时通过记录保留，不作最终检测力证明，也不把harness计作检出。I1–I6生产实现修复已复核关闭，I7是测试桥问题，不改变锁定MCP行为。

BUILD_TESTING OFF/SEMANTIC ON生产server实算SHA-256 `8f95984e296a29a53eea6df3ce0c87192ddc680b1979355261347bdf41e2f669`，与`build/search-mcp-real-production.log`相符。已有Qwen embedding资产经真实MCP服务完成2个固定中英查询、40个完整原文/出处身份，没有生成回答，不作通用质量或所有harness兼容承诺。模型与runner沿既有固定身份。

文档机械对齐：README简介“计划实现”改为已交付的RV32IM功能模拟器、Guest系统与文件实验、终端笔记和本地检索；目录分区补充实际host/检索与tools/服务职责，保留apps→os及生产不依赖tests约束。依据当前源码目录与main已交付0030范围；MCP仍在任务分支，不宣传为main已发布，不改变规格行为。

### 0031 I7桥修复后验（2026-10-17）

`build/search-mcp-stderr-red.log`真实子进程控制复现sanitizer误归非harness（5例1失败）；修后`search-mcp-stderr-green.log`6例通过。Wire.close先保留并检查stderr的SAN/UBSan，再判断返回码和owner；Python3.10 tearDown补查延迟_outcome.errors，避免指定断言失败被错误地升级为退出码harness。两个问题分别影响harness优先和owner归属，不可通过削弱其中一条解决。当前wire19场景、puregate6控制，fault仍12例。

修后Release重新完整106/106（65.97 s）；ASan完整106/106（179.64 s）属于此前全量，最后三个测试文件改动后四个MCP套件定向4/4（22.93 s）见`build/search-mcp-asan-bridge-final.log`。两次执行范围明确分开，不宣称最新树又完整跑了106组ASan。实际expired-write变异已能命中唯一指定断言，统一16组最终复验仍待；先前15/16失败历史保留。

### 0031 本机最终验收（2026-10-17）

本节保留I8发现前的验收快照；修后当前状态见下节“I8：继承信号状态修复与复验”，不得据旧树通过记录提交。

最新完整Release106/106（65.97 s）、Windows65/65（45.68 s）通过。ASan/UBSan完整106/106（179.64 s）是最后三份测试桥文件变动前的全量，变动后MCP四套件定向4/4（22.93 s）通过；这两个执行范围保持分列。上述默认及后验均0失败、0SKIP。Linux可选工具/provider配置注册122总=106默认+16实际组、9默认puregate；SDK是显式外部集成验收，不计默认CTest或普通CI。

统一最终实际变异16/16（279.58 s，-j3）通过，证据`build/search-mcp-all-actual-current.log`及立即保存的`mcp-all-actual-current-LastTest.log`（78885字节）。其中mcp_mutation132.23 s，13个缺陷全部匹配指定suite、owner与具体断言，baseline/no-effect/wrong-owner/wrong-assertion控制通过，0存活、0harness。expired-write现命中唯一指定断言mcp_expired_output_not_written；先前15/16的harness失败原值保留，不能算检出或删去。I7修后puregate6、wire19等细项以ASan bridge保存明细为证；release空明细不作为细项来源。

15份生产/CMake/fake/测试文件的最终SHA快照与当前输入逐一一致；测试桥三个文件变动另有delta，生产实现未因门禁错误修改。官方SDK2.3.0在生产工具上三模式实际版本、两工具/错误/取消/复用/active close通过；production OFF真实MCP两固定中英查询共40出处已验，结果仅证明该语料和接口范围，不生成回答或承诺普遍检索质量。

本机实现及验证完成，原独立I1–I6审查与I7发现保留；复用原独立角色第4轮，检查冻结树源码、测试证据与全文文档对齐；结果待报告，九项总审尚待。AGY仅编辑建议，Root实现者矩阵不冒称独立技术PASS；远端PR/CI未执行，功能未合入main，维护者交付与合入仍须审查。以上阶段待验语句保留为当时记录，当前验证状态由本节取代。

### 0031 I8：继承信号状态修复与复验（2026-10-17）

此前树18b038的独立第4轮与九项审核通过后，提交前发现I8：继承SIGCHLD忽略会自动回收worker，破坏waitable leader与PGID保留；继承阻塞SIGINT/TERM也会使约定的信号退出失效。旧树提交准许已暂停，未提交。`build/search-mcp-i8-red.log`实际13例1失败，唯一断言mcp_child_exit_stays_waitable；这是生产回归用例失败，不是变异检出。

`yan_mcp.c`现将SIGCHLD disposition复位为默认且清除flags，并解除本服务SIGINT/TERM/CHLD的阻塞；不修改无关信号或协议/API。这是落实锁定的owned回收和退出保证，原文已有责任→补齐继承环境下初始化，依据main信号设置与waitid路径。永久用例先discover同步，再检查/proc SigIgn/SigBlk，随后执行真实READY status与SIGTERM143；故障用例扩至13，新增两项指定变异使MCP清单扩至15，已在修后统一实际变异中指定检出。

修后生产OFF官方SDK三模式实际版本/两工具/取消重用/active-close通过，见`build/search-mcp-i8-sdk-production.log`。生产真实两固定查询40出处复验通过，见`search-mcp-i8-real-production.log`；server SHA为`57785ce3b8f36d506a1faa91945f3c117b48b126521b77d8e4171c5a661b144e`，模型/runner身份保持。新输入快照为`mcp-source-freeze-i8.json`；旧13缺陷、12故障与旧完整回归结果保留对应旧树历史，不冒作修后完整验证。修后完整Release106/106（83.83 s，0失败/0SKIP）已通过，见`build/search-mcp-i8-release-final.log`；另存`mcp-i8-release-LastTest.log`核当前14原生/19wire/13fault/pure6。完整ASan/UBSan106/106（126.47 s，0失败/0SKIP）亦已通过，见`build/search-mcp-i8-asan-final.log`及另存`mcp-i8-asan-LastTest.log`。Windows编译输入未变，旧65/65（45.68 s）仅在其原配置范围继续作为证据。统一16实际组16/16（285.08 s，-j3）亦通过，见`build/search-mcp-i8-all-actual.log`及另存`mcp-i8-actual-LastTest.log`（79137字节）；MCP157.20 s，15条DETECTED逐项匹配suite/owner/assertion，baseline/no-effect/wrong-owner/wrong-assertion负控通过，0存活/0harness。15份I8输入SHA快照与当前文件一致。同独立会话必要修复复核及新exact树九审待完成，当前不得沿旧准许提交，PR/CI/维护者合入仍待。

**测量caveat**：ASan 最后测试桥变动后四套件 4/4（22.93 s）为**定向后验，不作完整 106 组重跑**；**不能用注册数量或默认回归代替实际检测力**；随后发现 I8 继承信号状态问题，旧树提交准许已暂停，后续当前复验见前段，不沿用旧 13 缺陷记录作新 15 清单通过，**旧树准许不恢复**。


### 0031 功能提交与远端验证（2026-10-17）

原独立角色第4轮与唯一I8必要修复复核已完成，I1–I8无未闭合finding；新树`b06cb8f79632524ffc3343c2e6499097a23a4897`九项总审通过，旧18b038提交准许仍撤回。完整能力提交`4452e11c5b109549350c9a33593bc33f3e647b36`与该树一致，规格提交06463a34及失败/修复历史保留，已推送并建立[PR #34](https://github.com/YanBo-maker/YanOS/pull/34)。上述冻结时点“必要复核/九审/PR/CI待”的记录保留，其当前状态由本节取代。

[CI运行39034985243](https://github.com/YanBo-maker/YanOS/actions/runs/39034985243)精确对应上述功能head，三项成功：Linux Release68/68（30.44 s）、Linux Debug ASan68/68（90.82 s）、Windows Debug65/65（84.71 s），0失败、0SKIP。远端配置TOOLS OFF、SEMANTIC OFF，不包含本机106组中的MCP/provider、SDK、真实模型与16实际变异验收；这些本机证据仍按各自范围记录。日志为`build/mcp-feature-ci-{release,asan,windows}.log`，run/jobs身份另存JSON。这里只记录已完成的功能head CI，不预写后续文档提交结果。

项目所有者于2026-10-17明确批准PR #34按merge commit合入main，实际合并时间21:21:13 +08:00，提交`a9a1e9c2f5911008fde334560d2d07cab602bc0c`。合并树`ce004f45f04ba1bdae23058ff033d60e4102a5dc`与已审交付文档head `393753ae662ef8f1db1c3a1fa39a2dc3ddd3d34a`相同；06463a3、4452e11和393753a三个阶段提交均保留在main历史。上述冻结时点待合入记录保留，由本条批准与合入事实更新。实现交付完成，学习理解仍由项目所有者判断。AGY仅文稿建议，独立子Agent按用户本阶段替代dsh授权完成技术审核，不混称dsh或AGY技术PASS。

已交付基线：[0030 可核验检索上下文包](specs/0030-retrieval-context-json.md)，项目所有者于2026-10-16整体批准，授权形成规格后继续实现。

- 规格：search可选text/json、同次证据身份与完整原文范围、成功后发布及输出失败边界已通过独立只读审核，于2026-10-16 15:21:58 +08:00锁定，已提交3e84826。
- 实现：evidence共享路径、CLI格式参数、完整段收集与yyjson序列化已完成；分配失败验证、semantic实际变异扩充及命名输入夹具隔离已落实。
- 验证：原生22例、JSON独立oracle40场景及1个Unity用例内16个分配失败注入点通过；semantic专项26个实际缺陷已检出。首轮完整默认回归的夹具失败已修复，Release102/102（270.73 s）、Windows65/65（123.03 s）复验通过；ASan/UBSan102/102（406.37 s）及统一十五组实际变异15/15（380.18 s）亦通过，均0失败、0SKIP。独立最终对齐及九项总审核通过，功能提交5299136对应三项远端CI已通过；项目所有者已明确批准，经PR #32合入main。
- 用户审查：项目所有者于2026-10-16明确批准PR #32按merge commit合入main并保留阶段历史；理解程度由项目所有者判断。

### 0030 定向验证（2026-10-16）

规格提交为`3e84826fcc48fd37bcc4259e46d81a09d4815c84`。`build/search-context-core-red.log`中原17例通过、新5例因UNSUPPORTED stub失败，随后`search-context-core-green.log`为22 Tests/0 Failures/0 Ignored。`search-context-json-red.log`实际执行旧CLI，收到ERROR USAGE/退出2，独立JSON验收未通过；实现后`search-context-json-green.log`记录JSON专项CTest1/1通过（5.30 s）。首次请求未获运行权限的动作没有执行，不算RED。JSON脚本内部场景数本条不推算。

这些是阶段定向证据，尚非冻结树全量验收；实现还在修改，内存失败、扩充实际变异及完整回归待完成。独立实现对齐、CI、维护者交付与合入审查分别待进行，默认文本与0029历史结论保持。

### 0030 首轮完整回归与夹具隔离修复（2026-10-16）

首轮真实默认CTest未全绿：`build/search-context-full-release.log`为100/102通过（289.78 s），失败terminal/editor两个gate；`search-context-full-asan.log`为98/102通过（458.59 s），失败terminal/editor/search/search_terms四个gate；`context-full-windows.log`为63/65通过（136.78 s），失败search/search_terms两个gate。这些是默认回归失败，不是预定变异FAIL。

四个旧gate的缺输入夹具以copytree复制整个仓库，只排除少数目录，越过了本任务输入边界；复制其它任务动态未跟踪文件时发生ENOENT/WinError。修复方向是按实际runner声明的命名输入复制，保留原分类、指定断言及硬缺输入/外依赖77控制，并验证助手不扫描仓库根或无关目录。此为验收夹具隔离问题，不能据此判定JSON语义失败，也不能在修后复验前宣称全回归通过。

定向明细`build/context-targeted-detail.log`确认原生22例、JSON oracle40场景，以及1个Unity用例内部16个分配失败注入点（不是16个原生用例）。`search-context-mutation-verified.log`确认26个semantic实际缺陷匹配指定suite/owner/具体断言；该专项不等于全部十五组实际变异通过。真实模型及JSON上下文包生产验收仍待最终记录。旧0029测量保持具名历史。

### 0030 修复后阶段验收（2026-10-16）

`tests/gate_fixture.py`按明确的runner输入清单复制文件，四个旧gate不再遍历复制仓库根；缺文件或路径逃逸不静默通过。自造夹具用禁止scandir的控制复现旧方式失败，再核命名输入、缺文件和路径约束，原owner/断言/分类及硬1/77控制保持。Linux八gate专项8/8（10.35 s）、Windows8/8（20.03 s）通过，证据为`build/search-context-isolated-gates.log`、`context-isolated-gates-windows.log`；首轮默认失败历史仍保留。

修后完整Release102/102（270.73 s）见`build/search-context-final-release.log`，Windows65/65（123.03 s）见`context-final-windows.log`，均0失败；ASan及统一十五组实际变异仍待终局。semantic定向12/12（22.92 s）见`search-context-semantic-targeted.log`；22个facade原生例、JSON40场景和1个Unity内部16个分配失败点、26个指定断言实际缺陷分别记录，不混作同种计数。独立子Agent增量实现及夹具审核通过，冻结树最终对齐尚待。

生产工具实际SHA-256 `cc26bdbe108f3bebcd0eead11993967ba214391817f6696db8c4c5d91f310d20`与`build/context-real-json/real-model-report.json`一致。显式`--json-context`真实模型验收10查询、200个原文出处，核四身份、全文与排序；固定小语料仍8/8相关Top5、8个无literal命中，两个无关问题各返回20候选。报告的`source_sha256`是整镜像完整性hash（910f6498…2a00e），`logical_source_sha256`是上下文使用的逻辑库hash（cbbc2bf4…21ab8），两者不能互换。模型、runner及来源前后保持，结果不作为通用置信或零误检承诺。该显式效果验收不进默认CTest/普通CI。

### 0030 本机最终复验（2026-10-16）

最终默认Release102/102（270.73 s）、ASan/UBSan102/102（406.37 s）、Windows65/65（123.03 s），统一十五组实际变异15/15（380.18 s，-j3），均0失败、0SKIP。Linux工具/provider开启默认102组，含新增JSON与内存可靠性两项，连同实际变异共117组；实际组仍十五组、默认puregate仍八组，没有把新增断言当新增组。证据为`build/search-context-final-release.log`、`search-context-final-asan.log`、`context-final-windows.log`及`search-context-final-mutations.log`，各detail另存；实际变异使用独立CTest日志目录，避免并行默认回归覆盖明细。semantic组的26项缺陷再次匹配指定suite/owner/具体断言。

实现与本机可靠性、JSON原文/身份验收完成；独立最终文档对齐及九项总审核通过，功能提交对应远端CI通过，所有者已批准PR #32合入main，不把0030通过写入0029历史。首轮100/102、98/102、63/65及阶段“待终局”记录保留为当时执行快照，由本条最终复验取代当前验证状态。

**测量caveat**：JSON 40 场景、1 个 Unity 内 16 个分配注入点与显式真实模型 JSON 验收分别记录，**不把其场景数当CTest组数**。

### 0030 功能交付与远端CI（2026-10-16）

规格提交`3e84826fcc48fd37bcc4259e46d81a09d4815c84`与功能提交`5299136172ab30594501cb978240ed69298e6acc`保留，[PR #32](https://github.com/YanBo-maker/YanOS/pull/32)已于2026-10-16 20:41:20 +08:00经所有者明确批准合入main，merge为`5170cf0772c1384a2bba1ed22fdb70bb053faca9`。合并树与已审交付文档提交8b635e5相同，规格3e84826、实现5299136和文档8b635e5阶段历史保留。独立只读子Agent第4轮及同角色必要复核关闭F1–F4，完整实现、实际证据和全文文档对齐通过；总审核九项通过，功能树为`0fd3637832b934e27d50e275d17af86ca1e929b4`。F1/F2修正下一步与历史导读的当前导航，F3修正全局当前102/117并保留0029具名历史，F4准确限定JSON分配失败的已验范围；历史数字和锁定行为不改。

功能head5299136的[CI运行38900656017](https://github.com/YanBo-maker/YanOS/actions/runs/38900656017)三项成功：Linux Release68/68（28.18 s）、Linux Debug ASan68/68（89.14 s）、Windows Debug65/65（56.69 s），均0失败、0SKIP。CI使用TOOLS/SEMANTIC OFF，不覆盖本机102组的可选provider/JSON工具、十五组实际变异或人工真实模型验收。公开日志为`build/context-feature-ci.log`及对应JSON。该记录只对应上述功能head，不预先声称后续文档提交的CI结果。文档提交`8b635e53a22c2e61db542e04d0401168112d7cbd`的[CI运行38901710359](https://github.com/YanBo-maker/YanOS/actions/runs/38901710359)亦三项通过，与功能head记录分别绑定。所有者已明确批准PR #32合入main，理解由项目所有者判断。

已交付基线：[0029 Host侧语义检索](specs/0029-host-semantic-search.md)，于2026-10-14 21:11 +08:00经项目所有者整体认可并授权形成规格、继续实现。

- 规格：可选Linux/WSL C17只读Host工具、本地模型受控进程、确定分段与物理出处、旁置索引身份失效及精确top20，已锁定。
- 实现：只读Host来源、文本/分段、身份与索引、精确排名、受控provider和CLI已完成；Guest检索、YanFS格式与既有能力保持。独立只读dsh对齐和总审核已完成，经所有者批准合入main。
- 验证：2026-10-15冻结树Release100/100（294.77 s）、ASan/UBSan100/100（423.51 s）、Windows MSVC65/65（141.66 s），统一十五组实际变异15/15（321.87 s），均0失败、0SKIP。Linux工具/provider开启配置注册100默认/115总计、八个默认puregate；生产工具真实模型复验另列。
- 用户审查：整体方案已认可；项目所有者于2026-10-15明确批准PR #30按merge commit合入main并保留历史，学习理解由项目所有者判断。

### 0029 冻结树本机验收（2026-10-15）

完整默认证据为`build/search-semantic-final-release.log`、`search-semantic-final-asan.log`和`semantic-final-windows.log`；统一实际变异为`search-semantic-final-mutations.log`，注册快照为`search-semantic-final-counts.log`。Linux同时启用TOOLS和可选SEMANTIC，包含真实受控fake child的provider24场景、CLI31场景及默认puregate10项控制；Windows不包含Linux provider/POSIX。原生facade17、SHA8、text34、corpus9、POSIX5，独立文本oracle690和排名oracle50通过。上述用例数不等于CTest套件数，provider关闭配置的初轮97结果保留为历史，不宣称推算的其它配置已测。

新增semantic19个实际缺陷均命中指定suite、owner与具体断言，no-effect、wrong-owner、wrong-assertion和harness优先控制通过；独立专项见`build/search-semantic-mutation-final.log`，统一十五组中的semantic实际组亦通过。原始日志保留在`build/semantic-mutation-final`及各实际变异工作目录；变异内预定FAIL不是默认回归失败。结构记录scalar_count、保留零、name padding/合法名校验缺口已补永久用例和变异。两次变异构建harness错误修后重新执行，没有计为检出；实际output holder别名缺陷命中指定断言。缺仓库输入硬1、外部依赖77由puregate逐项验证。

BUILD_TESTING OFF生产工具重新构建，最终实际工具SHA-256 `19cb7a9df54701c4491c679a7147da466a62872d1fae1f3d20ea3bd49771b352`与`build/semantic-real-final/real-model-report.json`一致。真实Qwen Q8_0在固定21篇笔记、10个问题中，8个有标签问题的Top5各至少有一个相关出处，8个没有literal命中；两个无关问题仍各返回20候选。模型SHA `06507c7b42688469c4e7298b0a1e16deff06caf291cf0a5b278c308249c3e439`、runner SHA `be637d0423071dfe307c0ab5579ceeff7252f7395ddf65d8cbf40da98e637b5b`保持，源/模型/runner前后不变。执行日志为`build/search-semantic-real-model-final.log`，该轮rebuild7.63 s、status1.90 s、search2.62–2.84 s；峰值RSS1213312 KiB，约1.16 GiB。只证明该固定小语料及本机测量，不代表通用准确率、零误检或其他机器性能。

真实效果脚本`tests/semantic_model_check.py`由操作员显式运行，实际调用生产工具和外部模型，不使用fixture向量冒充模型；它不注册默认CTest、不进入普通CI。手动提供模型、runner与`/usr/bin/time`，缺生产工具硬失败，缺外部依赖明确77并保持效果待验。通用命令见README；fake向量/独立oracle验证可靠性，不能替代这项人工触发的真实效果验收。

本机完整验收、真实复验及独立dsh/总审核已完成。功能提交`9ad39eddbe88e9abda5fe107e5989512917ff92d`已建立[PR #30](https://github.com/YanBo-maker/YanOS/pull/30)，保留前置Spec Lock `e29e04b`。2026-10-15，[CI运行38613451617](https://github.com/YanBo-maker/YanOS/actions/runs/38613451617)对应上述功能head，三项成功：Linux Release68/68（35.36 s）、Linux Debug ASan68/68（87.95 s）、Windows Debug65/65（90.61 s），均0失败、0SKIP。远端TOOLS/SEMANTIC均关闭，不等同本机工具/provider开启的100组、十五组实际变异或人工真实模型验收。项目所有者随后明确批准PR #30合入main，合并提交为`79fdde6a07eabff6f0f50cf0e90e0bc2cdb45cee`，树与已审8c8f2fe完全一致；前置规格e29e04b、功能9ad39ed及状态8c8f2fe阶段提交保留。

**测量caveat**：Windows 不包含 Linux provider/POSIX，**不能把计数直接等同Linux覆盖**。

提交前fake runner的执行位固定为100755，并移除provider/CLI测试自行chmod的两行，避免测试改变tracked文件模式。配套后验provider单项1/1（12.45 s）保持24场景，CLI单项1/1（1.81 s）保持31场景，日志为`build/search-semantic-fixture-mode-check.log`与`search-semantic-fixture-cli-check.log`。生产代码与断言不变，上述完整回归耗时保留原执行，不冒称因包装修正重跑。以下分项初验、失败与待验文字保留为当时阶段记录，由本节最新冻结树结果取代其当前状态，不删旧结论。

### 0029 分项推进历史

### 0029 provider、CLI与模型初验（2026-10-15）

新增独立double cosine/排序oracle实际50例通过，单项CTest1/1（0.67 s），见`build/search-semantic-rank-oracle.log`；它使用可控向量核排名可靠性，不证明真实模型效果。provider最初18个生命周期场景1/1（5.35 s），CLI25场景1/1（1.46 s），日志为`search-semantic-provider-green.log`与`search-semantic-cli-green.log`。后续provider加固后24场景1/1（12.19 s）通过，见`search-semantic-provider-ownership.log`；不能把早期CLI记录冒作这些修补后的完整复验。

provider曾将JSON中的1e-100转换为全零float后仍返回OK，修为按转换后的向量检查范数；另有child延迟提前退出却把stop记为OK，修为PROVIDER。原失败分别保留在`search-semantic-provider-underflow.log`、`search-semantic-provider-delayed-before.log`。当前还加固waitpid/EINTR、TERM后限时KILL/reap、版本进程回收与版本长度、active BUSY、health响应上限和固定运行参数；独立审查与后续冻结验收继续进行。

BUILD_TESTING OFF的生产工具已构建，使用真实Qwen Q8_0对预先固定的21篇笔记、10个问题完成初验：8个有标签问题的Top5均至少含一个相关出处，8个没有literal命中；两个无关问题仍各返回20候选。报告`build/semantic-real/real-model-report.json`和执行日志`search-semantic-real-model.log`分别保存实际结果、工具/model/runner/fixture身份与误检。该轮rebuild约8.05 s、status2.00 s、search2.69–2.87 s；rebuild峰值RSS1213076 KiB、search1175504–1183912 KiB。仅此小语料结果，不构成通用准确率、置信度或性能保证。

该报告绑定工具SHA-256 `de3bdb1771c08358fcdc132ae6c8dd16530972b8c25286710724a0bdb6bb95e1`、模型`06507c7b42688469c4e7298b0a1e16deff06caf291cf0a5b278c308249c3e439`（639150592字节）与runner `be637d0423071dfe307c0ab5579ceeff7252f7395ddf65d8cbf40da98e637b5b`。runner报告版本0.6.0-dev且commit unknown，不能据此伪称其版本输出携带源码commit。源、模型、runner在该轮前后不变。此初验二进制早于上述provider进一步加固，现已由前节最终生产工具重建复验取代；本段原始数字保留，不作为最新二进制证据。

第一轮完整默认Release97/97（170.77 s）、ASan97/97（287.20 s）记录在`search-semantic-full-release.log`与`search-semantic-full-asan.log`，可选provider关闭，未覆盖provider；这些不是最终注册计数。Windows首轮两oracle因stdin文本模式失败，probe改二进制后五项专项通过，最新全默认仍待。新增结构变异/门禁与统一实际变异尚在准备，不宣称整阶段完成或CI通过。

### 0029 facade与索引专项（2026-10-15）

`build/search-semantic-core-fix-asan-build.log`严格构建后，`search-semantic-core-fix-asan.log`记录ASan/UBSan定向CTest6/6（7.25 s）：facade12例、SHA8例、text34例、corpus9例、POSIX5例与独立oracle690例。明细另存`build/semantic-chief-core-fix-asan-detail.log`。facade覆盖版本化索引、身份失效、全量cosine/top20、原文回读后输出、发布故障、holder别名与重入；corpus补长合法头后大正文和重复双CRLF调整跨8192上限。此前Release6/6（2.02 s）的facade10例属于新增两例前的树，记录在`search-semantic-facade-confirm.log`，不与当前12例混计。

实际ASan曾检出read_index成功路径遗漏临时record释放，累计54080字节、13次分配，见`search-semantic-asan-before.log`；修复后上述专项通过。另修正坏索引的close_read失败被CORRUPT状态观察掩盖，以及context地址跨度、query别名晚于解引用检查的问题，新增精确关闭错误和不可读高地址永久用例。上述core修补时完整生产工具、真实provider、效果、默认回归及实际变异仍待；后续分项与初验见前节，最终冻结验收另行记录。

POSIX open在后续依赖失败时可仍持有镜像描述符，调用者在任何返回后都须cleanup；当前CLI与测试遵守，cleanup关闭并置fd为-1且可重复调用。描述符释放由显式fd状态与幂等cleanup断言核对，ASan内存检测不能代替该断言。完整源码及文档对齐复核仍在进行。

### 0029 初步分项验证（2026-10-14）

`build/search-semantic-text-oracle.log`记录定向CTest5/5、2.16 s，包含原生SHA8例、text34例、corpus7例、POSIX4例及独立Python oracle690例。明细保存在`build/semantic-chief-primitives-targeted-detail.log`，只是当时分项执行，不能把其中构建注册序号当整体套件计数。整库扫描覆盖来源内容身份、整文件skip先于坏头、元数据正文/物理行号、恰8192段与下一段LIMIT；只读适配与临时文件发布已有初步测试，边界仍需独立审查和故障补强。

随后总审核发现只读适配误拒合法的4096字节单块空YanFS，原因是最小长度写成8192。实现已改为4096，并新增真实单块镜像挂载、list END与镜像不变断言；严格重建后POSIX单项CTest1/1（0.02 s）、5个原生用例通过，见`build/search-semantic-one-block.log`及`semantic-chief-one-block-detail.log`。前述5/5专项中的POSIX4例保留为修前历史，不冒称整组重新执行。

最初primitive与facade stub语义RED日志`search-semantic-primitives-red.log`、`search-semantic-facade-red.log`保留。元数据头长度夹具由26纠为实际28字节，POSIX测试每例复位writer；这些夹具修正不作为生产缺陷检出。上述初步分项时facade/index/provider/CLI与真实效果尚未通过；后续facade/index专项见前节，依赖准备或独立runner协议烟测仍不等于生产工具验收。

### 0029 首次提交前的锁定后工程澄清

2026-10-14：21:11 Spec Lock后、首次规格提交前，独立只读审查指出五项可使测试预期分歧的表述：原成功输出未限定skipped计数域，status未明确依赖与索引观察的先后，timeout范围没有显式USAGE映射，坏头的描述可能脱离整文件预检顺序，512标量未明确是否包括合成title。依据项目所有者已批准的整体方案，总审核在原范围内补齐工程契约：skipped为本次非文本逻辑文件数并与同身份header一致，非READY status无计数；可读源/model/runner为索引观察前置，源IO与模型/runner DEPENDENCY分开；非法timeout为USAGE；非文本只skip该文件，其他合法文件可发布；512及scalar_count仅计正文，不含title前缀。

原CRLF算法保持，新增边界例明确两个调整同时发生可使步进为446标量，不能误取447为下界。上述澄清由总审核落笔，原批准与锁定时间保留，不增功能范围；对应VERIFY组合输入已列，实施与执行验收仍待。status观察STALE退出0，search遇STALE错误退出3，两者不能混写。独立审查的报告文字错误不作为产品事实或通过证据。

### 已交付知识关系导航基线

已交付基线：[0028知识关系导航](specs/0028-knowledge-relations.md)，于2026-10-11 16:24 +08:00经项目所有者整体批准并锁定。

- 规格：links按声明顺序、backlinks可查缺失目标、related按双向/单向链接与共同标签解释排序；只读观察现有头，无新磁盘格式。
- 实现：独立关系service、shell可选绑定与生产应用注入已完成，独立实现审查无剩余阻塞发现。
- 验证：2026-10-14完整复测本机Release90/90（92.36 s）、ASan/UBSan90/90（154.99 s）、Windows MSVC58/58（42.50 s）；统一十四组实际变异14/14（274.04 s），均0失败、0SKIP。Linux注册90默认/104总计，含七个默认puregate；全部复测均于2026-10-14完成；0027结果保留为历史交付。
- 用户审查：整体方案已批准；项目所有者于2026-10-14明确回复“合入吧”，PR #26已合入main，学习理解由项目所有者判断。


功能实现提交`be99b8e18c713e225111c1e6deb54463ce904ba8`已推送并建立[PR #26](https://github.com/YanBo-maker/YanOS/pull/26)，Spec Lock提交`3b3d068`保留。2026-10-14，[CI运行38507466007](https://github.com/YanBo-maker/YanOS/actions/runs/38507466007)对应上述功能head，三项成功：Linux Debug ASan60/60（47.24 s）、Linux Release60/60（30.98 s）、Windows58/58（77.59 s）。远端配置为TOOLS OFF，不等同本机90组工具/Guest与十四组实际变异。项目所有者随后明确批准merge commit，PR #26已合入main；合并提交`8349b7d5dfacd6ab86119045e0e25417d4687eec`的树与已审fcafb46完全一致，规格3b3d068、功能be99b8e及状态fcafb46阶段提交保留。0028交付后的阶段安排为阅读与运行，后续0029规格批准另见本页“已交付基线：0029 Host侧语义检索”；学习理解仍由项目所有者判断。

### 0028 本机验收（2026-10-14复测）

当前默认日志为`build/search-relations-review-20261014-release.log`、`search-relations-review-20261014-asan.log`、`search-relations-review-20261014-windows.log`，对应完整明细为`relations-review-20261014-*-detail.log`。2026-10-11冻结树历史测量保留：Release90/90（81.66 s）、ASan90/90（90.15 s）、Windows58/58（40.22 s），统一十四组14/14（275.89 s），原`search-relations-final-*`日志仍作为该轮证据。核心38例、shell25例、源身份耗尽1例与独立oracle237个查询通过。真实Guest健康8项、故障脚本23项通过；23项由3个健康基线、19个协议/I/O/TX注入和1个关系启动失败组成。RV32 API的35个唯一检查码2–36同时要求marker和实际tohost1，执行顺序不要求升序。所有关系查询断言全镜像不变。

故障要求响应计数、fired及TX已发送字节数精确匹配；输出失败必须等于健康输出的精确前缀。末回执字节已经发送后的postcheck失败可留下已发送的OK前缀，仍须致命退出，不能补写后续成功。启动失败使用真实生产ELF的链接wrapper强制关系init失败，要求RELATION_INIT和应用码22；未知应用码、panic和执行器异常仍归harness。最初分类上界21及unbind/help夹具错误修后均由完整默认复验，不把这些验证缺口计成生产缺陷检出。

当前统一实际变异日志为`build/search-relations-review-20261014-mutations.log`及`relations-review-20261014-mutations-detail.log`。新增关系18个缺陷命中指定suite、owner与具体断言，no-effect、wrong-owner、wrong-assertion和harness优先控制保留；默认关系puregate含8项控制。累计1556份原始日志（含10月11日保留记录）保存在`build/relations-mutation-final/retained`，不引用已不存在的临时目录作为明细。仓库缺源/脚本/ELF硬失败1，外部工具缺失77的边界由默认Guest门禁覆盖。

2026-10-14，BUILD_TESTING OFF、TOOLS ON的生产目标重新构建完成，并用其实际ELF运行健康8项通过，见`build/search-relations-review-20261014-production-build.log`及`search-relations-review-20261014-production-guest.log`；原生产配置保持。独立服务借用YanFs和纯格式层，shell只解析和格式化，生产应用不依赖tests。

2026-10-11布局测量见`build/search-relations-layout-stack-final.log`：Host/RV32关系对象12144/12136字节，shell4384/4356；index、note、shell、relation合计1619120/1619060字节，低于2MiB。index已包含linear，不重复计数。被测模块最大单函数帧Host608、RV32496字节，RV32关系服务192；这些数值不是完整调用链或ISR嵌套栈峰值证明。查询借用期间FS稳定仍由调用方保证，无事务快照、关系缓存或自动断链修复。

### 0028 机械接口补全记录

总审核将三条示意query签名的`(context, name, sink, optional_summary)`补为`(context, name, sink, sink_context, optional_summary)`，并说明opaque上下文同步传给callback。依据为`os/note_relations.h`中`YanRelationRowFn`及三query公开声明，与既有元数据列表接口一致；补全原已批准callback责任，不改变行为、所有权、磁盘格式或Spec Lock时间。原阶段“尚未实现/待验”现由上述冻结树实测取代；0027及更早交付结论保持。

### 已交付笔记元数据基线

已交付：[0027笔记元数据与标签筛选](specs/0027-note-metadata.md)，于2026-10-07 17:56 +08:00经项目所有者整体批准并锁定。

- 规格：版本化同文件头、meta观察/单文件更新/列表、统一term API标签AND筛选；旧格式与无tag查询保持。
- 实现：纯格式、元数据服务、统一term API标签筛选、shell命令与生产Guest接入已完成，独立实现审查已完成。
- 验证：本机Release81/81（54.70 s）、ASan/UBSan81/81（93.49 s）、Windows MSVC52/52（20.63 s）；统一十三组实际变异13/13（190.50 s），均0失败、0SKIP。Linux注册81默认/94总计，含六个默认puregate。功能提交180d18e的远端三项CI已通过；下列0026结果保留为历史基线。
- 用户审查：整体方案已批准，项目所有者于2026-10-11明确批准PR #24合入main（7451c85caa0b61e31add60a6374c326993471686）；学习理解由项目所有者判断。

功能实现提交`180d18e94b38af88f8fdb67d86931db8e50eca5a`已推送并建立[PR #24](https://github.com/YanBo-maker/YanOS/pull/24)，前置Spec Lock提交`7eb143d`保留。2026-10-11，[CI运行38123445607](https://github.com/YanBo-maker/YanOS/actions/runs/38123445607)对应上述功能head，三项成功：Linux Release54/54（13.68 s）、Debug ASan54/54（61.13 s）、Windows52/52（58.97 s）。远端配置为TOOLS OFF，不等同本机81组工具/Guest和十三组实际变异；本机测量原值保持。CI成功与所有者合入批准分别记录。项目所有者随后明确批准merge commit，PR #24已合入main；合并提交`7451c85caa0b61e31add60a6374c326993471686`的树与已审c1f27e完全一致，前置规格7eb143d、实现180d18e和状态c1f27e阶段提交保留。

### 0027 本机验收（2026-10-08）

完整默认证据为`build/search-meta-release-default-verified.log`、`search-meta-asan-default-verified.log`、`search-meta-windows-default-fixed.log`；实际变异单独运行，证据为`search-meta-all-mutations-verified.log`。新增metadata21个实际缺陷均命中指定suite、owner与具体断言，五个严格基线和no-effect控制通过，wrong-owner/wrong-assertion逐项拒绝误计；持久明细见`build/search-meta-note-mutation-detail.log`。原生格式55例、服务27例、缓存/发布故障6例、filtered13例、shell21例通过；格式独立oracle627例，标签资格与排序独立oracle108个夹具在scan/index/index-repeat三条路径对照。源耗尽、旧无tag查询与原有能力保持在完整默认覆盖内。

生产Guest健康7项通过，故障脚本共22项通过（19个故障注入和show/list/update三个健康基线），RV32服务/direct index探针26个唯一检查码同时要求marker和实际tohost1。故障要求响应3–8或精确TX位置真正触发，错误后无额外块请求；发布后回执失败保留已提交镜像，不承诺回滚。BUILD_TESTING OFF、TOOLS ON的生产构建完成应用、执行器与mkfs三个目标，用该生产ELF复跑健康7项通过，见`search-meta-production-config.log`、`search-meta-production-build.log`、`search-meta-production-guest.log`。

Host/RV32的index、note context与shell合计1606968/1606920字节，低于2MiB；index内已经包含linear及metadata资格scratch，不重复计数。index分别1572048/1572032字节，note30544/30536，shell4376/4352；info/workspace各1920、filter1058。被测模块最大单函数帧Host608、RV32496字节，RV32服务128、格式80、shell208；这不是完整调用链或ISR嵌套栈峰值证明。原始测量见`build/search-meta-layout-stack-final.log`与对应`.su`。

初次默认中的旧search语法兼容失败、Windows缺输入诊断路径repr不一致，以及统一变异首轮注入锚点失效，均在修后重跑；未把夹具、编译或注入harness错误计成缺陷检出。缺仓库输入硬1、缺外部依赖77及指定suite/owner/assertion纪律保持。元数据更新成功回执为OK meta set/tag/link，使用与读取边界见[README](../README.md)及[0027](specs/0027-note-metadata.md)。本机验收、远端CI与所有者合入批准分别记录；0027合入事实见“已交付笔记元数据基线”。

### 0027 分项实施历史（2026-10-08）

以下保留分批推进时的计数、失败和待验状态；上述完整验收取代其当前状态，不改当时记录。

纯格式层提供bounded parser、canonical encoder及字段校验，与YanFS保持分离。格式专项CTest在Linux Release和ASan/UBSan各2/2通过，证据为 `build/search-meta-format-review-green.log`、`search-meta-format-review-asan.log`；原生55例和独立Python oracle619例的详细记录亦已核实，Windows MSVC同两项通过。这些结果只覆盖格式层，不是完整默认回归。

元数据服务实现prefix观察、全库头预检后列表、幂等分支及实际变更的单次replace。Linux Release专项CTest1/1通过，含27个原生用例，证据 `build/search-meta-service-green.log`。测试区分数据块写入与目录发布，收紧观察读预算，使用合法名称检查别名，并覆盖日期、tag/link真实增删顺序及最后字段清除后保留17字节空头。服务ASan/Windows、标签查询集成、真实Guest、故障与变异门禁仍待执行；不能据此声明整体交付。

filtered term首轮Linux专项CTest4/4通过：原生13例及独立oracle的108个夹具，在scan、index、index-repeat三条路径对照资格、排名、摘要与无写盘，包含容量LIMIT回退；证据 `build/search-meta-filter-first.log`。真实source耗尽的filtered专项亦通过，日志 `build/search-meta-exhaustion.log`，仍以SCAN运行并报告坏头METADATA。index地址跨度防御与服务缓存观察修后Linux专项3/3通过（故障6例、filter13例及真实耗尽），日志 `build/search-meta-cache-filter-reviewed.log`；缓存/filter两项在ASan和Windows各2/2通过，分别见 `search-meta-asan-cache-filter.log`、`search-meta-windows-cache-filter.log`。RV32服务API探针23个检查通过，要求NOTE_METADATA_API_PASS及实际tohost1；facade RV32探针亦通过。新metadata实际变异仅覆盖格式/service/filter的14个缺陷，均命中指定suite/owner/assertion，见 `search-meta-actual-mutations.log`，不代替全部变异组或shell验收。

真实Guest故障脚本记录16项通过，见 `build/search-meta-guest-faults.log`，包含协议响应3–8、show输出故障与成功发布后的回执故障；回执故障是前三字节已输出后的失败，不能称回执首中末均覆盖。健康Guest首轮5项通过、1项夹具harness错误，shell原生14例中2例失败，仍须修复复验。此前binding stub的14/12 RED保留为tests-first记录，命令实现与整体交付尚未验收。

### 0027 锁定后FEFF字段值裁定

2026-10-08：原文“识别到的头内出现UTF-8 BOM字节序列为METADATA”与“未列的合法字符按原字节保存”存在冲突：U+FEFF不在列出的C0/DEL/C1或White_Space集合，却被头内全面禁令覆盖。实际输入是title/tag值的首、中、末含UTF-8 `EF BB BF`，两种解读分别会接受或返回METADATA。总审核报告矛盾，主Agent向项目所有者提出裁定；项目所有者明确回复“保留头内 FEFF 禁令，明确字段值也拒绝”。

总审核据此将0027补为头内FEFF禁令明确包括title/tag值，未列合法字符规则须先服从这一禁令；byte0的marker前BOM仍是无头旧文件，正文FEFF保持原字节。原Spec Lock时间与其它行为不变。本条为所有者批准的语义消歧，不由Agent自主放宽。独立oracle新增title/tag首中末六例、正文一例、字段名前一例，共627例，Linux专项已通过，证据 `build/search-meta-format-current-rule.log`；原619例多配置记录保留。

扩展真实Guest故障22项通过，日志 `build/search-meta-guest-faults-expanded.log`：协议响应3–8逐项要求完整响应计数等于注入目标，IO亦精确计数；show/list输出失败及成功发布后回执首、中、末均要求健康输出的精确前缀、fatal退出与无后续I/O。发布后镜像必须等于健康已提交镜像，失败不回滚。RV32服务与direct index extent探针增为26个检查，marker与实际tohost1通过，见 `build/search-meta-rv32-service-index-api.log`。shell/健康Guest修后专项与完整默认仍待最终结果，不能把这些分项写成整体验收。


### 已交付词项索引基线

当前交付：词项搜索与可重建索引，[0026](specs/0026-term-search-index.md)于2026-10-07 10:10 +08:00经项目所有者整体批准并锁定。

- 规格批准：search词项组、同一行AND、倒排位置索引、top20排序与摘要、rebuild/status/clear、source身份与完整scan回退按整体交付；grep旧literal保持。
- 实现：term facade、流式参考backend、RAM索引、排序摘要和shell管理已完成，任务分支 `codex/knowledge-index`；grep字面基线保持。
- 验证：本机Release67/67（37.91 s）、ASan/UBSan67/67（75.33 s）、Windows MSVC41/41（20.19 s）；统一十二组实际变异12/12（203.40 s），均0失败、0SKIP。Linux现注册默认67/开变异79；独立实现审查已完成，无阻塞发现；功能提交77f03fd的 [CI运行37568965627](https://github.com/YanBo-maker/YanOS/actions/runs/37568965627) 三项成功。
- 用户审查：整体方案已批准，项目所有者于2026-10-07明确批准PR #22合入main（c84b2e78ed1e6953bf05f7bd1c3cc93ff730bf58）；学习与理解程度由项目所有者判断。

功能实现提交 `77f03fd4334b2d5a8fbcf90f6feab93cb4b46c62` 已推送并建立 [PR #22](https://github.com/YanBo-maker/YanOS/pull/22)，前置规格提交 `fd0e3c1` 保留。上述CI对应这一功能head：Linux Release43/43（13.43 s）、Debug ASan43/43（27.83 s）、Windows41/41（30.12 s）。CI采用默认TOOLS OFF配置，不等同本机67组工具/Guest及十二组实际变异验收；两类记录分别保留。用户整体规格与PR #22合入均已明确批准；合并提交c84b2e78ed1e6953bf05f7bd1c3cc93ff730bf58的树与已审1e787a4完全一致，前置规格及实现提交保留。CI成功与所有者合入批准分别记录。

### 0026 锁定后查询组数补齐

2026-10-07，原文“最多16组；仅折叠ASCII大小写后按组内容去重”未明确上限在去重前还是之后计算。实际冲突例是17次CPU/cpu：先计数会拒绝，去重后计数则为一组。项目所有者明确批准“按去重后的不同组计数（推荐）”；总审核据此将0026改为canonical去重后的不同组最多16，17次重复合法且不重复加分，17不同组INVALID/CLI USAGE、零I/O，并补VERIFY边界。此为首次规格提交前的授权语义补齐，实现和执行验证尚待完成，旧通过记录不作此条证据。

### 0026 锁定后不可缓存重建补齐

2026-10-07：原0026只规定身份耗尽后UNCACHEABLE、search完整扫描，以及容量超限的rebuild错误，没有明确健康源身份耗尽时显式rebuild的结果。独立REVIEW03提出F8；`index_build_locked` 的 `!before.cacheable` 分支返回OK且不读盘，暴露这一遗漏。项目所有者明确批准“返回 OK rebuild，index status 显示 UNCACHEABLE（推荐）”。总审核将条款补为健康MOUNTED且身份耗尽时OK rebuild、零磁盘I/O、不发布READY/LIMIT、保持UNCACHEABLE和零计数；Root已补真实耗尽永久断言，尚待构建执行。整体实现与验证仍进行中，不将该批准当通过证据。

### 0026 本机验收（2026-10-07）

本轮默认与变异结果分别来自 `build/search-index-final-default-fixed.log`、`search-index-asan-final-default.log`、`search-index-windows-final-default-fixed.log` 和 `search-index-final-mutations.log`。默认与实际变异分开执行，不把分项耗时拼成统一结果。原生FS116、来源耗尽3、term58、index36、index耗尽1、shell term31用例均通过；独立Python Unicode/regex oracle在scan、index、index-repeat三条路径各320例，对照完整结果、分数、摘要、截断与无写盘。

真实生产Guest健康8项、故障17项通过，包含容量LIMIT后的scan故障protocol7–10；故障发生后不再请求块设备或报告成功。RV32 facade探针61个唯一检查码通过，需同时有SEARCH_TERMS_API_PASS和实际tohost1；它使用fake backend，覆盖32位地址跨度、别名、生命周期与sticky错误，不代替实际文件匹配。证据 `search-index-api-repair-verify.log` 与 `search-index-fallback-fault-detail.log`。

新term20个实际缺陷均命中指定suite/owner/具体断言，no-effect、wrong-owner、同owner wrong-assertion真实控制及多suite harness优先控制通过。十二组统一变异0存活、0harness。首轮门禁的缺传递源/TypeError及editor基线缺头是harness失败，修后重跑；首轮Linux默认API unused helper严格编译失败，Windows门禁默认GBK读UTF-8失败，均保留记录，不能计检出或通过。Windows改显式UTF8-sig读取后完整复验，hard repo1/外部依赖77规则不变。

索引对象sizeof Host1564040、RV321564024字节，总静态预算在2MiB内。RV32单帧最大FS528、index查询512/build480、shell192字节；实物生产ELF text62960/data40/bss1654608。fresh ext4 BUILD_TESTING=OFF、TOOLS=ON构建无Unity及Clock skew警告，生产ELF实际8健康项通过。特定健康场景观测已分配task0栈使用1808字节、8次块响应；这是路径观测，不是完整嵌套、trap或所有错误路径的峰值证明。

索引仅RAM、重启EMPTY；身份变化使READY/LIMIT失效，标识耗尽永久UNCACHEABLE并scan。整次查询要求调用方保持FS不变，不新增强制锁或跨进程快照；绕过FS直接改镜像不在身份契约内。无持久索引、词典分词、Unicode规范化、短语或模糊检索。 RV32 API验收使用宿主nm读取符号，当前环境已实际通过；存在但不支持该ELF的nm导致HARNESS2，不伪报SKIP。独立最终审查确认交叉alias和指定suite门禁修复已闭合，无阻塞发现；故障脚本说明已同步LIMIT回退及包含挂载的完整响应计数。

上面两条锁定后补齐段保留当时“尚待执行”的历史记录；现已由17重复/17不同组、真实耗尽rebuildOK/零I/O/UNCACHEABLE零计数永久测试验证取代，批准依据和旧原文不删。阅读 [0026](specs/0026-term-search-index.md)、[term接口](../os/search_terms.h)、[index](../os/search_terms_index.c)、[独立oracle](../tests/search_terms_reference.py)。整体规格及PR #22合入已获所有者批准，理解程度由项目所有者判断。

**测量caveat**：五个默认puregate不算实际变异组，`-E '_mutation$'`保留它们；变异检查默认关闭，合并前显式运行。

### 已交付字面检索基线

当前交付：知识检索基础设施，[0025](specs/0025-knowledge-search.md) 于2026-10-06 13:10 +08:00经项目所有者批准并锁定。

- 规格批准：grep通过Search API与backend vtable检索，字面byte匹配、完整长行、NUL预检整文件跳过；语法、流式reader、稳定借用前提与错误传播见0025。
- 实现：Search facade、线性backend、grep前端和生产应用注入已完成；不建立索引或修改磁盘格式。任务分支为 `codex/knowledge-search`。
- 验证：Linux Release默认55/55（32.50 s）、ASan/UBSan默认55/55（51.39 s）、Windows MSVC默认32/32（4.25 s）；十一组实际变异11/11（142.77 s），0失败、0SKIP。Linux注册66=55默认+11实际；分项和边界见「知识检索验收」。
- 用户审查：整体SPEC与PR #20合入均已获项目所有者批准；2026-10-07经PR #20合入main，merge为 `9b8a01f`，树与已验交付一致。原交付 `061b0aa` 与路径修补 `2d41afe` 保留。修后[CI运行37559213922](https://github.com/YanBo-maker/YanOS/actions/runs/37559213922) 三项成功；学习与理解程度仍由项目所有者判断。

### 已交付文件管理基线

当前交付：文件重命名与复制，[0024](specs/0024-file-rename-copy.md) 于2026-10-05 18:22 +08:00获项目所有者整体批准并锁定，交付提交为 `8e1bcbd`，项目所有者于2026-10-06批准 [PR #18](https://github.com/YanBo-maker/YanOS/pull/18) 合入main，merge提交为 `9ab2488`，树与已验收交付一致。任务分支 `codex/file-rename-copy` 保留。

- 规格批准：mv/cp拒覆盖；rename原槽、同名零I/O；copy新槽新extent逐块复制任意二进制并清零尾块，数据成功后发布目录；状态顺序与故障边界沿既有契约，编辑态不执行两命令。
- 实现：文件系统rename/copy、终端mv/cp、真实Guest与故障验收已完成，磁盘格式、块协议及编辑模式保持。
- 验证：本机Windows默认29/29（2.27 s）、Linux Release默认49/49（19.29 s）、ASan/UBSan默认49/49（36.98 s）、十组实际变异10/10（97.01 s），0失败、0SKIP；当前Linux注册49默认、开启实际变异后59组。分项与边界见「重命名与复制验收」。**测量caveat**：新默认 Guest 文件管理及故障验收由 Linux 工具配置注册，**Windows 计数不能直接与其比较**；`-E '_mutation$'` 保留默认 puregate，`-R '_mutation$'` 只选十组实际变异。
- 用户审查：整体SPEC与PR #18合入均已批准；学习与理解程度仍由项目所有者判断。

### 已交付多行编辑基线

当前能力：多行文本编辑整体实现与验证完成，[0023](specs/0023-multiline-text-editor.md) 于2026-10-05 09:22 +08:00经项目所有者批准并锁定，交付提交为 `1009c61`。项目所有者已批准整合能力合入main，PR #16的merge提交为 `dc7f8fe`；学习与理解程度仍由项目所有者判断。交付阶段分支 `codex/multiline-editor` 和基线read状态优先修复 `1daae9f` 保留，功能行为与规格不变。

- 规格批准：edit NAME、a/r/d/p/w/q、16KiB静态草稿、合法UTF-8文本与已有TAB、保留LF/CRLF/无末LF、一次save和取消不写盘；普通保存错误留稿，FS或输出fatal沿0022。项目所有者已认可形成规格并继续实现。
- 实现：公共编辑核心、应用模式路由、真实Guest与故障验收已完成；原八命令与文件系统格式保持。0023记录公开接口、确认token与新增应用原因码18–21。
- 验证：最终Release默认47/47（28.88 s）、ASan/UBSan默认47/47（48.86 s），十组实际变异10/10（130.76 s，均-j3），0失败、0SKIP。编辑核心64例、真实Guest15项与故障33项通过；11个编辑器变异均命中指定owner及具体断言。细节与限制见本页「验证」。
- 用户审查：具体行为与PR #16整体合入均已批准；学习与理解程度仍由项目所有者判断。

### 已交付终端与状态优先修复

终端八命令在 `a8e1026` 交付；2026-10-05的 `1daae9f` 修复read先状态后参数，符合锁定0021，没有修改规格语义。修复后Release默认43/43（17.16 s）、ASan/UBSan默认43/43（33.15 s）、九组实际变异9/9（87.45 s，均-j3），0失败、0SKIP。旧交付、修前及修后测量保留在「验证」，交付审查与学习仍由项目所有者判断。

### YanFS 交付基线（阶段记录）

下列保留当时交付与审查状态；后续PR #16的合入批准见“Git整合与Windows兼容复测（2026-10-05）”。

YanFS 初版整体实现与验证完成，交付待用户审查。[0021](specs/0021-yanfs.md) 于2026-10-03经项目所有者批准并锁定；格式化、挂载、列目录、读取、创建、整文件覆盖、删除和空间回收按同一格式交付。该阶段分支为 `codex/yanfs`，提交 `24b80bb`；持久化后端此前交付在 `d2efd72`。本轮批准终端方案不改变YanFS交付审查状态。

**测量caveat**：八组实际变异分开执行（原七组 7/7（165.16 s）、YanFS 一组 1/1（7.18 s）），**不拼接为一次八组的耗时**。

- 规格批准：单根目录最多 63 文件，连续 extent 分配，覆盖先写新数据再发布目录；唯一元数据块写失败可能导致拒挂，不承诺断电一致性。
- 实现：FS 核心、Linux mkfs、Guest 块适配与整体用例已完成；名称与输出边界、失败后的缓存发布、完整响应消费等审查项已修复。
- 验证：最终 Release 默认 37/37（34.67 s）、ASan/UBSan 默认 37/37（56.59 s）；八组实际变异分别通过，详细命令与证据见本页「验证」。下文 0020 和早期阶段的结果保留为历史，不混作本轮文件系统证据。
- 用户审查：整体方案已认可，实现交付与理解程度待项目所有者审查。

## 已完成

- RAM 生命周期、小端读写、宽度与范围检查。
- Bus 的单 RAM 映射、对齐检查及错误信息。
- Machine 初始化、整机复位和内存镜像装载。
- CPU 的 32 个通用寄存器、x0 语义、PC 和独立复位。
- CPU 经 Bus 读取 32 位机器码；取指保留 PC、寄存器和内存。
- 21 条 RV32I 整数计算指令的单步执行，支持清单见 [整数计算规格](specs/0006-integer-alu.md)。
- 六条条件分支与 JAL、JALR，支持目标对齐检查和返回地址写回，见 [控制转移规格](specs/0007-control-flow.md)。
- LB、LBU、LH、LHU、LW、SB、SH、SW，经 Bus 访问 RAM，见 [Load / Store 规格](specs/0008-load-store.md)。
- 符号扩展、32 位回绕、移位量屏蔽及编码拒绝后的状态保持。
- 同步异常进入、mepc / mcause / mtval、MIE / MPIE 状态保存与 MRET 返回。
- 六种 CSR 指令与机器模式 CSR 集合；ECALL、EBREAK，以及 FENCE 与 FENCE.I（单 hart、每次取指重读 RAM，两者都只推进 PC）。
- 机器模式中断：`mie` / `mip` 的 MSIP、MTIP、MEIP 三位，全局 `mstatus.MIE`，中断进入（mcause 最高位置 1、mepc 指向未执行指令、mtval 为 0）与 MRET 返回，原因码优先级 MEIP > MTIP > MSIP，见 [机器模式中断规格](specs/0012-machine-interrupts.md)。
- 单 hart CLINT：标准基址 `0x02000000`，msip、mtimecmp、mtime 的 32 位半字读写；mtime 只由 Host 的离散 tick 推进，不读宿主墙上时钟。
- 单 context M-mode PLIC：标准基址 `0x0c000000`，priority、pending、enable、threshold、claim / complete，source 0 保留，只有 pending、enabled 且 priority 大于 threshold 的源拉高 MEIP。网关按电平语义工作：设备线 asserted 且该源未被 claim 时置 pending，源被 claim 后在 complete 之前不再重新 pending，complete 时线仍 asserted 才重新 pending，线 deassert 则撤销尚未 claim 的请求；平台用 `yan_plic_set_level(plic, source, asserted)` 双向驱动设备线，旧的 `yan_plic_raise` 已移除，见 [PLIC 网关与设备中断线规格](specs/0016-plic-gateway-and-irq-lines.md)。网关另经独立验证：对抗用例加 40000 步随机差分参考模型，唯一存活的变异由新增的边界用例闭合。
- UART 字符设备（[0015](specs/0015-uart-device.md) v3）：标准基址 `0x10000000`，`TXDATA`、`RXDATA`、`STATUS`、`CONTROL`、`IRQ_STATUS` 五个寄存器。`STATUS` 的三位是 `TX_READY`、`RX_READY`、`CONNECTED`，`TX_READY` 的语义是"此刻写 `TXDATA` 是否会被接受"，与写入路径用的是同一个判据，因此不会出现"报告就绪却拒绝写入"；没有 backend 时三位全 0，两个方向都以 `YAN_UNAVAILABLE` 拒绝（`include/yan/status.h` 为此新增该状态码），驱动据此可以 headless 运行而不是一直空转。单字节接收缓冲，`IRQ_STATUS` 的 `RX_IRQ_PENDING` 写 1 清除，接收线经平台映射到 PLIC source 2。Host 侧 backend 是 `YanUartTerminal`（`tx_ready` / `tx_write` 两个回调），`yan_uart_push_rx` 注入接收字节；Guest 侧旧控制台驱动保留在 `os/console.c`，中断读行与末字节输出检查由0022新增层承担。早期分支交付记录保留在下方历史段。
- Host 传输通道（[0014](specs/0014-host-transport-channel.md)）：标准基址 `0x10001000`，标识寄存器、两个共享 `RING_BASE` 的字节环、门铃与中断寄存器。`yan_transport_configure` 校验环的大小与落位，`G2H_TAIL` / `H2G_HEAD` 由 Host 驱动；Host 侧 `yan_transport_host_consume` / `host_publish` 在未配置时返回 `YAN_UNAVAILABLE`。越界不由 `DOORBELL` 判定，而由 Host 记账 API 在搬运时判定并置 `STATUS.OVERFLOW_DETECTED`，`DOORBELL` 只做通知。Host→Guest 中断线经平台映射到 PLIC source 1。
- `os/` 层与控制台：`os/platform.h` 重述 Guest 侧 UART 与 PLIC 源号常量，`os/console.h` 冻结控制台接口（`connected` / `putc` / `puts` / `getline`，没有阻塞入口）。0022新增 `line`、`terminal` 与 `shell`，生产 `apps/` 依赖 `os/`；两者均不引用 `tests/`，测试可以引用生产层。2026-10-05当前include扫描与生产ELF链接输入核对无测试依赖；旧控制台约束见 [0017](specs/0017-console-and-os-layout.md)，新增层见 [0022](specs/0022-terminal-file-operations.md)。
- 最小 M-mode Guest 环境：`tests/guest/mtrap_entry.S` 提供入口与 Direct 陷阱向量（固定 20 字帧、保存调用者保存寄存器与被中断的 `sp`），`mtrap.c` 提供统一调度与 CSR 访问，`guest_devices.h` 提供 Guest 可见的 CLINT / PLIC 地址与访问封装，见 [Guest 启动与统一 trap 环境规格](specs/0013-guest-trap-environment.md)。
- `yan_run` 已经改用 `yan_machine_init_with` 组装 `YanMachine` 并逐条调用 `yan_machine_step`：四个设备窗口（CLINT、PLIC、UART、transport）都解码，设备中断线由平台每步采样进 PLIC，`mtime` 每条指令推进一次。UART 接收中断因此在该执行器下可达（`guest_terminal` 的接收中断场景由红转绿），transport 窗口的 `MAGIC` 也能读到；`-h` / `--help` 打印用法到标准输出并返回 0；这两种拼写、未知选项与无参数的退出码由 `guest_terminal` 的四条 CLI 断言固定，它们在缺交叉工具链时也先于 SKIP 门槛执行（`tests/guest/run_terminal.sh`）。`yan_difftest` 保持不连接设备。
- RV32M 的 MUL、MULH、MULHSU、MULHU、DIV、DIVU、REM、REMU，包含除零和有符号溢出规则。
- 面向外部验证模型的只读 CPU 架构状态快照接口。
- RV32 ELF32 镜像加载与符号表解析；`tohost` 与签名区都由符号决定，不依赖固定地址。
- 只读的差分比较模块，输出出错指令、首个不同寄存器与两侧完整寄存器表。
- `yan_run` Guest 执行器：最大步数、`tohost` 退出、签名区导出、JSONL 架构状态记录，以及区分「通过 / Guest 报错 / 未终止 / Host 错误 / 已导出签名」的退出码。
- `yan_difftest` 差分执行器：加载外部参考模型，逐条比较架构状态，结束时比较整段 RAM。
- `yan_gen` 随机 RV32IM 指令流生成器（给定种子确定输出），以及 5 个手写 Guest 用例。
- C17 / CMake 构建、Unity 单元测试、CTest 及 GitHub Actions。

详细分层、覆盖边界与退出码见 [CPU 验证规格](specs/0011-cpu-validation.md)；该规格的「CTest 汇总」记的是 M1a 阶段的 21 / 22 / 28 / 29 组（已在规格里标注为当时快照）。当前0032注册查询为Release131总/114默认/17实际、ASan114默认（实际开关OFF）、Windows70默认；Linux默认114组及Windows70组、统一17实际组均已通过，最新范围见“0032 当前集成默认回归与Guest范围”；0031默认106/总122及完整记录保留为“0031 本机最终验收（2026-10-17）”历史；0030的102/117组、0029的100/115组、0028的90/104组及其日期化验收保留为历史；0025的55/66组、0024的49/59组、0023的47/57组、0022的43/52组与0020于2026-10-03的32/39组保留为本页历史测量。该规格另记下「外部验证层的测试只在 `YAN_BUILD_TOOLS=ON` 时注册」这条前提；最新已执行结果见上述0032集成记录；各阶段历史结果见本页「验证」的对应日期记录。

## 验证

### 知识检索验收（2026-10-07）

Linux Release默认55/55（32.50 s）、ASan/UBSan默认55/55（51.39 s）、Windows MSVC默认32/32（4.25 s），均0失败、0SKIP。Linux工具配置注册66=55默认+11实际变异，Windows不包含Linux工具与真实Guest验收。默认使用 `-E '_mutation$'`，保留四个 mutation puregate 和 `search_guest_gate`；实际使用 `-R '_mutation$'`，十一组11/11（142.77 s）。证据为 `build/search-portability-release.log`、`search-portability-asan.log`、`search-portability-windows.log`、`search-final-mutations.log`，总审核注册快照为 `search-chief-registration-release.json`、`search-chief-registration-asan.json`、`search-chief-registration-windows.json`。

核心92例、shell122例、真实Guest健康9项和故障13项通过；RV32公开API探针要求实际四字节tohost为1及SEARCH_API_PASS标记。BUILD_TESTING=OFF、工具开启的全新原生构建不依赖Unity，所产ELF健康9项通过，见 `search-production-native-configure.log`、`search-production-native-build.log` 与 `search-production-native-guest.log`。健康场景核目录空洞顺序、中文跨块、非法UTF-8安全显示、late NUL零结果、20KiB完整行和edit/mv/cp跨进程读回；只读镜像逐字节保持。

首次交付提交 `061b0aa` 保留；[PR #20](https://github.com/YanBo-maker/YanOS/pull/20) 首轮远端Windows为31/32，仅 `search_guest_gate` 失败。被测缺源脚本已正确返回1，失败来自门禁预期的临时路径拼写与脚本规范化后的路径不同。门禁在建树后统一resolve，并永久用Windows混合大小写别名复现，精确消息与硬失败1、外部依赖77的检查保持。修前21条路径控制失败，修后44条控制通过及上述三套默认回归通过；生产代码和实际变异组未受影响，十一组142.77 s与17缺陷证据沿用已实跑记录。修后CI运行37559213922三项成功，随后经项目所有者批准合入；本机与新CI成功不覆盖首轮失败记录。

Search实际17个缺陷（线性7、facade5、shell5）均命中指定owner的具体断言，0存活、0harness error。修后独立执行记录为 `search-mutation-final-detail-fixed.log`：strict双suite baseline及真实no-effect、wrong-owner、同owner wrong-assertion控制均符合预期。CTest的LastTest.log在随后pure运行时被覆盖；`search-final-mutation-details.log`复制时已只含pure记录，不能作为actual明细。纯门禁显式PASS标记、同owner无关断言、duplicate/footer与异常优先控制已复验；Guest gate的缺输入和分类控制也通过。

故障Guest在response3..8注入协议错误，覆盖预检、scan与match回读；实际IO错误注入预检首请求，核心测试另外覆盖三相位九个读请求。输出注入覆盖echo首/末、内容中/末及OK末，要求精确已交付前缀和fatal原因；来源错误时隔离前缀并显示诊断，不输出OK或继续exit。首次故障脚本遗漏既有ERROR SHELL_FATAL尾导致11通过2失败，修后要求精确suffix；重复执行曾因旧自有镜像被mkfs拒覆盖产生3个HARNESS错误，定点重建fixture后2/2通过，旧失败日志保留。API两次编译错误不作语义RED；真实缺外部Unity的77也不记通过。

线性查询借用FS和pattern期间必须保持稳定，这一前置条件不构成快照或全查询锁。预检与扫描两遍，匹配行另行回读；遇首个NUL即短路该文件。固定缓冲容纳任意长行，当前公开接口和线性context在RV32的sizeof分别为48和10316字节，静态持有；单函数帧最大528字节、线性query160字节、grep match80字节不证明完整调用链或ISR峰值。UINT32_MAX稀疏probe验证运算和地址边界，不表示4GiB全文实跑。不承诺所有Unicode不可见字符安全、索引性能、并发快照或故障后的完整结果集。本机验证与远端CI、维护者审查分别记录。

### 重命名与复制验收（2026-10-05）

Linux Release默认49/49（19.29 s）、ASan/UBSan默认49/49（36.98 s）、Windows MSVC默认29/29（2.27 s），均0失败、0SKIP。Linux启用工具与实际变异时注册59=49默认+10实际变异；十组实际变异10/10（97.01 s，-j3），FS19个、终端24个具名缺陷均命中指定owner和具体断言，0存活、0harness error。Windows配置不包含Linux工具与真实Guest验收，本机验证不代替远端CI或维护者审查。

证据为 `build/file-management-final-release-tests.log`、`file-management-final-asan-tests.log`、`file-management-final-windows-tests.log`、`file-management-final-mutations.log` 与保存的 `file-management-final-mutations-detail.log`；注册见 `file-management-registration.log`。Release用 `ctest --test-dir build/editor-release -E '_mutation$' -j3 --output-on-failure`，ASan配置默认49组，实际变异用 `-R '_mutation$'`；保留默认三个puregate，不把它们算实际变异组。

核心105例、shell89例、真实Guest14项、故障Guest16项通过。BUILD_TESTING=OFF的生产构建及其ELF完整14项也通过，没有宣称不同构建ELF字节相同。Guest RV32检查两名称位置的地址上界、context邻接和状态顺序，原wholeimage验收保持；输入审计15项控制通过，缺仓库source/script/ELF硬失败，真实缺外部编译器才77。

首轮故障验收曾14通过、2失败：注入阈值位于最后echo字节的输出后检查，实际命令未执行，应为LINE_UNAVAILABLE和原镜像；修正验收后16项通过。终端首轮实际变异23检出、1wrong-owner是owner名称拼写错误，门禁未误计检出；修正后24检出。后验三项CTest均通过，记录在 `file-management-corrections-tests.log`；这些失败与修正保留，没有把首轮写成通过。

native覆盖提交后回执首/中/末字节失败，真实Guest覆盖echo-boundary与回执中/末字节，物理首回执字节未单独注入。Guest I/O注入只针对下一请求；协议错配覆盖rename目录响应和copy响应3–7，metadata写后的错tag可留下已写新目录，不承诺回滚。最大u32大小仅验证NOSPACE、无I/O，未实跑4GiB成功复制。Guest静态栈单帧rename64、copy112、allocate528字节，不是完整调用链或ISR嵌套水位证明。实现与本机验证已完成，后续经项目所有者批准通过PR #18合入main；学习理解仍由项目所有者判断。本机验证、远端CI与合入批准分别记录，远端结果以对应运行记录为准。

### Git整合与Windows兼容复测（2026-10-05）

项目所有者授权整理Git并保留教学历史。整合分支用正常merge提交 `f4e9266` 连接 `1009c61` 与远端main的 `03f5b80`；merge树与 `1009c61` 的树完全相同，没有合入功能差异。兼容修复独立提交为 `bf99634`，项目所有者批准 [PR #16](https://github.com/YanBo-maker/YanOS/pull/16) 合入main，merge提交为 `dc7f8fe`，树与已验收的 `bf99634` 一致。各阶段提交和交付分支保留。

PR #16的 [CI运行37293184445](https://github.com/YanBo-maker/YanOS/actions/runs/37293184445) 与合入后的 [main运行37293609871](https://github.com/YanBo-maker/YanOS/actions/runs/37293609871) 均三项成功。本机验证、远端CI与合入批准分别记录；CI配置不代替下列本机工具与变异验收。

本机Windows首次VS2022 Debug构建失败：Host的常量对照测试包含 `os/platform.h`，其中裸RISC-V汇编不能由MSVC解析；测试另有C4127常量条件、C4244/C4267窄化警告，源码中文字符触发C4819。修复限于四个文件：CMake为MSVC启用 `/utf-8`，保留 `/W4 /WX`；platform仅在RISC-V Guest定义真实fence，Host只声明，误调用不会被空实现掩盖；boot改用等价数值断言并先检查RAM范围再转换偏移，clint先断言低word范围再显式转换。没有压低警告级别、删除测试判断或修改设备行为。

- Windows MSVC 19.44 Debug、工具关闭：`ctest --test-dir build/git-windows -C Debug --output-on-failure`，29/29，4.02 s。
- Linux Release：`ctest --test-dir build/editor-release -E '_mutation$' -j3 --output-on-failure`，47/47，17.67 s。
- Linux ASan/UBSan：`ctest --test-dir build/editor-asan -j3 --output-on-failure`，47/47，31.65 s。
- Linux十组实际变异：`ctest --test-dir build/editor-release -R '_mutation$' -j3 --output-on-failure`，10/10，88.14 s。

均0失败、0SKIP。Windows29组仅是该平台本机配置，不包含Linux工具与真实Guest验收；Linux注册仍为57组，其中默认47、实际变异10。Windows RED、修后构建与测试日志为 `build/git-windows-red.log`、`build/git-windows-build.log`、`build/git-windows-tests.log`；Linux构建及测量分别保存于 `build/git-linux-release-build.log`、`-release-tests.log`、`-asan-build.log`、`-asan-tests.log`、`-mutations.log`。本机验证与远端CI、PR审查分别记录，远端结果以对应运行记录为准。

本轮Linux生产ELF重新编译，实际RISC-V反汇编仍含fence，证据为 `build/git-guest-disassembly.log`；总审核另用小程序确认Guest编译产生fence、Host误调用链接失败。下方编辑器交付与早期阶段测量保留原值，本次复测不替换历史耗时。

### 多行文本编辑（2026-10-05）

最终配置使用Linux/WSL工具链，Release开启实际变异，Debug开启ASan/UBSan且关闭实际变异。Release注册57组，其中默认47组、实际变异10组；默认三个 `*_mutation_gate` 随回归运行，不被 `_mutation$` 过滤。构建日志 `build/editor-final-release-build.log` 与 `build/editor-final-asan-build.log` 均完成，没有warning/error匹配。

- Release默认：`ctest --test-dir build/editor-release -E '_mutation$' -j3 --output-on-failure`，47/47，28.88 s。
- ASan/UBSan默认：`ctest --test-dir build/editor-asan -j3 --output-on-failure`，47/47，48.86 s。
- 十组实际变异：`ctest --test-dir build/editor-release -R '_mutation$' -j3 --output-on-failure`，10/10，130.76 s。

上述均0失败、0SKIP；保存日志分别为 `build/editor-final-release-tests.log`、`build/editor-final-asan-tests.log`、`build/editor-final-mutations.log`，实际变异逐项证据保存在 `build/editor-final-mutations-detail.log`。11个编辑器变异均命中唯一指定owner和具体断言，0存活、0harness error，涵盖LF、CRLF、完整载入、容量拒绝、q无写、修改不立即写、固定create/replace、提交后输出失败以及名称内嵌NUL。真实no-effect与wrong-owner控制先运行；puregate拒绝同owner无关断言、marker只出现在stderr/PASS、缺metadata、重复记录及异常footer。

全量结束后补强editor puregate的PASS-marker构造：先以永久检查复现fixture丢掉marker，再显式放入PASS记录；FS已有此记录，新增同类构造检查。两组puregate后验2/2（1.14 s），日志 `build/editor-final-pure-pass-marker.log`，总审核另行运行确认。只修改控制输入，不改生产、实际变异或指定断言；以上全量测量保留为本轮真实执行，不伪称重跑耗时。

核心64例覆盖文本/EOL、16384容量原子性、输入/地址边界、重入、保存与输出故障。真实生产Guest15项用独立struct/zlib和完整镜像oracle核新建、修改、取消、空间不足、跨块中文及同进程连续会话；新进程cat读回保存字节。33项故障含两个健康baseline，分别核首/中/末输出字节、加载/保存IO以及两块加载响应错tag；应用原因19/17/9精确匹配，输出前缀与镜像分别断言。保存已发布后的输出失败保留新文件，不声称回滚。

新增原生门禁复核发现共享分类器此前只要求owner；本轮补具体assertion marker及永久same-owner无关断言、marker非FAIL、duplicate和harness优先控制。YanFS10项、终端14个native项和6个runtime项现均通过对应判据；旧真实检出与测量保留，不把这次门禁缺口改写成历史回归失败。另以tests-first修复editor显式长度NAME中的NUL被截断为合法前缀；64例中包含完整拒绝和合法非NUL终止短名，总审核原探针重新严格ASan编译确认拒绝。

生产 `BUILD_TESTING=OFF` 独立ext4配置构建三个目标并运行同15项Guest验收，日志 `build/editor-off-final-build.log` 与 `build/editor-off-final-guest.log`，不依赖Unity或测试Guest库。当前ELF text 29920、data 40、BSS 80108字节；editor对象静态持有。11个生产C单元的90个静态帧合计2480字节、单帧最大528，editor start为144、app为96，无动态帧；这是编译器帧报告，不构成完整调用、递归或ISR嵌套栈上界证明。

故障driver只注入一次下一块请求IO失败，未单独注入保存的第二次metadata写失败；该边界仍沿0021。单根目录、连续extent碎片与覆盖峰值空间、单metadata写失败可能拒挂、无断电恢复、无deadline以及UTF-8按byte退格等限制保持。实现与验证完成，用户交付审查和理解程度仍待项目所有者判断。

### 规格与实现匹配复核（2026-10-05）

已批准的0021双输出重叠限制已落入规格、实现和永久测试；read有效字数清零、list两输出保持、无I/O及非重叠/零长度路径均核实。STATUS尾段仍称“实现修正与执行验证仍待完成”，属于未收口的补充时记录，本轮保留原文并标明后续落地。

独立审查另发现read先拒绝NULL/context别名字数指针、后检查状态，违反0021既定 `initialized → BUSY → FAULTED → MOUNTED → 其他参数` 顺序。真实探针在BUSY、FAULTED、未挂载配合NULL时均返回INVALID；补永久用例后先得到73例1失败，再把guard移到字数检查前。状态错误时仅有效且非context别名字数清零，无效指针不写；健康状态下无效参数仍为INVALID。真实callback中的BUSY组合检查整个FS缓存、输出哨兵和I/O增量不变。此项修实现以符合锁定SPEC，不新增接口例外或修改语义。

- 修复后Release：`ctest --test-dir build/terminal-release -E '_mutation$' -j3 --output-on-failure`，43/43，17.16 s。
- 修复后ASan/UBSan：`ctest --test-dir build/terminal-asan -j3 --output-on-failure`，43/43，33.15 s。
- 九组实际变异：`ctest --test-dir build/terminal-release -R '_mutation$' -j3 --output-on-failure`，9/9，87.45 s；终端20项与YanFS10项均0存活、0harness error。

均0失败、0SKIP；默认43组、Release开实际变异52组。日志为 `build/spec-imple-audit-20261005-fixed-release-default.log`、`-fixed-asan-default.log`、`-fixed-mutations.log`，前置构建日志分别为 `-fixed-release-build.log`、`-fixed-asan-build.log`；独立生产OFF配置三目标重建完成，记录在 `-fixed-production.log`。总审核在自有目录另行严格C17、ASan/UBSan编译运行核心73例全通过，并重编独立探针确认BUSY/FAULTED/NOT_MOUNTED精确返回，未复用旧二进制。

本轮修前默认43/43的19.22 s/34.85 s属于修前树，旧核心72例全绿也未覆盖新组合，不代替修后结果。只读审查报告不代替这些执行证据；read/list批准条款无遗漏，返回优先级错配已关闭。README的生产apps分区、STATUS过期依赖统计和历史导航已机械纠正，旧规格与阶段结论未改。

### 历史测量：Guest 终端文件操作（2026-10-04）

WSL Linux、GCC 11.4、C17 严格警告，启用工具并具备 Python、Unity 与 RISC-V 交叉编译器，未配置外部参考模型。默认注册43组；Release开启实际变异后共52组，包含九组实际变异。默认的两个 `*_mutation_gate` 是分类器负控，必须保留在默认套件中。

- Release默认：`ctest --test-dir build/terminal-release -E '_mutation$' --output-on-failure`，43/43，50.40 s。
- Debug ASan/UBSan默认：`ctest --test-dir build/terminal-asan --output-on-failure`，43/43，77.88 s。
- 九组实际变异：`ctest --test-dir build/terminal-release -R '_mutation$' -j3 --output-on-failure`，9/9，86.57 s；新终端组14个native与6个runtime非等价缺陷均命中具名具体断言，20检出、0存活、0harness error。

默认与变异结果均0失败、0 SKIP。默认保存为对应目录 `final-default.log`，变异汇总和完整输出为Release的 `final-all-mutations-fixed.log`、`final-all-mutations-fixed-detail.log`；具名终端变异证据保存于 `build/terminal-final-mutation-evidence/`。两个配置完成 clean-first verbose 构建（`final-build.log`）；Host核心、native shell/line及真实runtime driver启用ASan/UBSan，生产Guest仍是严格 freestanding RV32IM，未受Host sanitizer插桩。独立 `BUILD_TESTING=OFF` 配置实际构建生产ELF、yan_run与yan_mkfs，不依赖tests或Unity。

九组变异运行前后149个source/test/CMake输入的SHA-256相同。之后仅澄清shell.h中“FS从未初始化的普通INVALID”与“已初始化但未挂载的致命NOT_MOUNTED”注释，声明和实现未改；附加Release/ASan native shell/line各2/2通过（0.04 s/0.10 s）。最终149项清单总审核复算与当前文件一致。新的独立生产构建再次以实际ELF、yan_run与yan_mkfs执行files七场景，7通过、0失败、0harness error。

shell 66个Unity用例、line 40个用例、launcher 15个PTY/生命周期用例、生产Guest files 7个场景和真实UART/runtime 27个场景随默认回归通过。真实窗口核对RXDATA保留、source2 mask/ack/wake/complete、消费后rearm、predicate只读与BLOCKED期间另一任务推进；六个输出阶段分别注入首/中/末字节失败，绑定精确应用故障码及输出前缀。独立whole-image oracle核对成功写、新进程读回、拒绝行不改盘和提交后输出失败仍保留新文件。cat显示以CPython严格UTF-8 decoder与16项literal自检作为独立判据。

初期shell/FS别名探针触发invalid bool读取，修正为地址检测先于bool读取；TTY信号窗口探针曾出现属性未恢复，修正为raw前安装handler、restore后释放handler。PTY强制回收测试补SIG_IGN后READY屏障和实际-SIGKILL断言；receipt末byte注入曾命中CR，改为按接受byte计数命中末LF。内部oracle自检异常归HARNESS2。首次九组变异为8通过、1失败（124.34 s）：FS fatal变异预期误写unmount reason15，实际FAULTED可卸载并错误健康exit；门禁正确拒绝wrong-owner。改为绑定实际tohost1与预期SHELL_FATAL12后重跑，得到上述最终9/9。此前原八组8/8、185.04 s及默认43/43的45.75 s/75.97 s是独立阶段快照，不代替最终结果。早期局部green不代替这些失败与修复证据。

限制保留：单行文本、按byte退格、不提供完整Unicode编辑；EOF不可见Guest，断开不产生新的IRQ，不能保证BLOCKED立即发现断开。没有输入deadline或WFI，空闲仍耗CPU；SIGKILL不保证TTY恢复。FS连续extent、覆盖峰值空间、唯一metadata块、无断电一致性和自动修复沿0021。实现交付与理解程度由项目所有者判断。

### 历史测量：YanFS 初版（2026-10-03）

WSL Linux、GCC 11.4、C17 严格警告，启用 `YAN_BUILD_TOOLS`，具备 Python、Unity 与 RISC-V 交叉工具链，未配置外部参考模型。该阶段默认注册 37 组；Release 开启变异后共 45 组，包含八组实际变异。默认的 `yanfs_mutation_gate` 是分类器负控，不能被宽泛的 `-E mutation` 排除。

- Release 默认：`ctest --test-dir build/yanfs-release -E '_mutation$' --output-on-failure`，37/37，34.67 s。
- Debug ASan/UBSan 默认（变异关闭）：`ctest --test-dir build/yanfs-asan --output-on-failure`，37/37，56.59 s。
- 原有七组变异：`ctest --test-dir build/yanfs-release -R mutation -E '^yanfs' --output-on-failure`，7/7，165.16 s。
- YanFS 变异：`ctest --test-dir build/yanfs-release -R '^yanfs_mutation$' --output-on-failure`，1/1，7.18 s；十个非等价缺陷全部命中指定 owner 断言，0 存活、0 错误归因、0 harness error。

以上均 0 失败、0 SKIP。八组变异分两次运行，不合成为一次八组的耗时。最终默认汇总与完整输出分别保存为两个目录的 `final-default.log`、`final-default-detail.log`；变异为 Release 的 `existing-mutations.log` 和 `final-yanfs-mutation.log`、`final-yanfs-mutation-detail.log`。两个配置均完成 clean-first verbose 构建；构建与验证前后 127 个源码文件的 SHA-256 相同，总审核再算当前文件也无差异。

FS 核心 72 个 Unity 用例、adapter 25 个用例均通过。核心覆盖 CRC、规范名称与填充、保留字节、extent 越界/重叠、碎片与覆盖峰值空间、五个名称接口读前边界检查、输出别名、读失败前缀、BUSY、FAULTED 与缓存发布。adapter 覆盖 16 字节设备错误即时退出、半帧与分段载荷、非法头不等待、完整 wrong-op/tag 响应消费、提交 AGAIN 停用及标签回绕。mkfs 独立 Python oracle 与数据短写、metadata 短写、seek、flush、close 五类 Host 故障均通过。

Guest 整体用例在真实块层与协作式运行时执行创建 5 字节、覆盖 5000 字节、删除和再分配，最终 writer 3175487 步；两个新 reader 进程各 577282 步，镜像逐字节不变。Host 独立构造并核对整个 4096 字节元数据及全部 65536 字节镜像，decoder 自测拒绝 CRC 重封后的名称填充变化、尾零与邻块变化；CRC 损坏、有效 CRC 的 extent 重叠、版本错误分别拒挂。reader-before-writer 负控绑定精确 NOT_FOUND 结果、断言码和阶段；Guest 32 位地址范围越界输入返回 INVALID、不执行 I/O。

分类器的 26 项负控与跨套件异常优先级控制通过；完整 Unity footer、逐项 PASS/FAIL/IGNORE 计数及退出码必须一致。真实 no-effect 对照存活，wrong-owner 不计检出，崩溃、挂起、sanitizer、构建错误归 harness。九条源码/依赖探针通过：仓内源、测试或执行器缺失硬失败 1，只有缺外部编译器或 Unity 才返回 77；检查仅改临时副本。

独立只读源码审查与复审提出的名称扫描、合法响应消费、状态输出与检测力缺口已修复并验收；只读审查不代替执行验证。初版仍限制单根 63 文件与连续 extent，碎片和覆盖峰值空间可能导致 NOSPACE；唯一元数据块失败写可能拒挂，无数据 CRC、断电一致性、自动修复或响应 deadline。生产故障恢复需停止当前 `yan_run`，由新进程重开镜像并挂载；Guest 卸载/重挂不清除 Host 故障。实现与验证完成，交付审查与理解程度由项目所有者判断。

### YanFS 阶段验证与修复记录

task02 首次核心执行为 64 个用例、3 个失败、0 个忽略（`task02.log`）；task03 核心 68 个用例通过，核心与 mkfs 两组 CTest 2/2、0.21 s。task04 核心与 mkfs 通过，adapter 因严格编译后无可执行文件记为 Not Run；task05 核心 Release/ASan 专项通过，adapter 的 empty-ring 夹具未复位导致 24 例中 1 例失败，修正后通过。

task06 Guest 专项 1/1、12.62 s，首次八项变异有 owner 失败记录，但分类器仍错误接受空成功输出及不自洽 footer；task07 完整 footer/计数与异常优先级修复后复验通过。task08 补充合法 CAPACITY 帧回答 WRITE 的完整消费、未挂载 read 字数清零，以及越界/覆盖借旧 extent 两项变异，再运行上述最终默认与专项。修复前默认 Release 37/37、32.89 s，ASan 37/37、55.87 s 保存为 `before-task08-default.log`，属于修复前树，不代替最终结果。

### 历史测量：0020 持久化块镜像（2026-10-03）

WSL Linux、GCC 11.4、`YAN_BUILD_TOOLS=ON`，具备 Python 与 RISC-V 交叉工具链，未配置外部参考模型。默认注册 32 组：22 组 Host/Unity、9 组 Guest 验证及 1 组 Python 门禁负控；Release 开启 `YAN_ENABLE_MUTATION_TESTS=ON` 后注册 39 组。总审核独立核对配置、注册表与本轮保存的命令日志。

- Release：`ctest --test-dir build/closeout-persistent-release -E mutation --output-on-failure`，32/32 passed，21.10 s。
- Debug ASan/UBSan：`ctest --test-dir build/closeout-persistent-asan --output-on-failure`，32/32 passed，22.99 s。
- 七组变异：`ctest --test-dir build/closeout-persistent-release -R mutation --output-on-failure`，7/7 passed，157.64 s。

以上均 0 失败、0 SKIP。日志分别保留为各目录的 `final-default.log` 与 Release 的 `final-mutations.log`，不依赖会被后续 CTest 命令覆盖的 `LastTest.log`。`host_disk` 当前 10 个用例，`persistent_block_mutation` 检出 9 个非等价缺陷；baseline 与 no-effect 对照均存活。新增用例确认失败后读写不再调用文件 I/O，以及短写的 4095 字节在重开后仍存在、邻块保持原样，随后完整写可成功。

Host 变异逐项绑定表中指定的测试断言，无关断言失败负控不能计检出。Linux 测试专用执行器在真实关闭镜像后注入失败，CLI 验证 Guest 成功后最终退出 5、打印关闭失败诊断且镜像不变；忽略关闭失败返回值的隔离变异被测试拒绝。简单 reader 初始负控固定要求字节比较失败码 `0x80000008`。

25 个组合门禁负控通过；fake-wait、yield-once、omit-write 各命中声明的 Guest 断言码与阶段，wrong-block 命中 Host 字节比对。no-effect 存活，pure-hang 不计检出，编译失败负控由门禁检查拒绝。缺源与依赖共六个探针通过：缺执行器或被测 `host_disk.c` 返回 1，缺外部编译器返回 77，未移动工作树源码；记录在 Release 的 `source-probes.log`。

本轮验证正常运行与跨进程可见性，不验证断电持久性；文件后端仍是单写者、同步 Host I/O。外部参考层与 MSVC 工具目标本轮未运行。独立源代码审查及针对性复审未发现阻塞项，提出的断言归因与 CLI 关闭边界缺口已补强；只读审查不代替测试执行。用户已批准契约，交付审查仍待进行。

### 历史测量：2026-09-24 持久化组合门禁

2026-09-24 总审核复验：Linux 构建启用 `YAN_BUILD_TOOLS=ON`，具备 Python 与 RISC-V 交叉工具链，未配置外部参考模型。默认注册 **32 组**：22 组 Host/Unity、9 组 Guest 验证及 1 组 Python 门禁负控；开启 `YAN_ENABLE_MUTATION_TESTS` 后共 **39 组**，新增 7 组变异检查。

本轮 Release 默认套件 **32/32 passed，21.46 s**；`persistent_combined_mutation` **1/1 passed，6.21 s**。25 个门禁负控全部通过，原始的两个总审核复现负控原样通过。四个变异分别命中预定证据：fake-wait 为 writer `0x50000014 / phase 10`，yield-once 为 writer `0x50000013 / phase 10`，omit-write 为 writer `0x50000011 / phase 20`，wrong-block 为 Host 镜像字节不一致。无行为变化对照存活，纯挂起与编译失败不计检出。

修复前同日总审核实测 Release **31/31，22.84 s**、Debug ASan/UBSan **31/31，24.54 s**、全部变异组 **7/7，154.95 s**。本轮修改 Python 判据并新增负控，未重跑 ASan 全量与其余六组变异；这些历史结果不记为当前 39 组全量通过。外部参考层本轮未运行。

组合用例覆盖已完成响应的快速路径、背压下的阻塞与中断唤醒，以及写入后重新启动读回。Host 在两个模拟器进程之间独立核对全部 32768 字节，reader 逐字节核对目标块、快速路径块与邻块，再确认镜像未被改动。成功写响应要求完整写入及 `fflush` 成功；当前实现不保证断电持久性或失败写回滚，I/O 失败后拒绝后续读写，关闭并重新打开才能恢复使用。该次测量时后端语义尚待规格裁定；2026-10-03的批准与锁定见[0020](specs/0020-persistent-block-image.md)及本页“历史测量：0020 持久化块镜像（2026-10-03）”。

**测量caveat**：每次提交前重新测量并记录配置、命令、通过与跳过数量，**历史耗时仅作参考**。

### 历史测量：M2a

下段保留2026-09-20的原始测量与当时统计说明。其中“本页其它段落若残留旧口径以本段覆盖”仅适用于当时记录，不覆盖后续阶段；当前已执行配置与结果见“0032 当前集成默认回归与Guest范围”，0032当前实现与待审状态见页首；0031历史规格与交付状态见本页“已交付基线：0031”。

GCC 11.4、CMake 3.22.1 下的 Debug 与 Release 构建注册 **21 组 Unity 套件**（共 **172 个用例**：`uart` 19、`plic` 15、`transport` 14，其余为既有分组；`boot` 由 4 增至 6，新增两条是 0017 的 A1 / A2）。启用 Guest 工具链与 `yan_run` 时默认另有 6 组 Guest 侧测试：`guest_trap_env`、`guest_terminal`、`guest_console`、`guest_golden`、`guest_runtime` 与 `guest_block`，合计 **28 组 CTest**；加 `-DYAN_ENABLE_MUTATION_TESTS=ON` 时为 **33 组**（再注册 `guest_console_mutation`、`device_mutation`、`guest_runtime_mutation`、`guest_block_mutation`、`guest_m2a_combined_mutation`）。**以下数字以本段为准**，本页其它段落若残留旧口径以本段覆盖。**两次独立测量**：总审核角色在全新目录实测默认 **28/28 passed，25.21 s**、`ctest -R mutation` **5/5 passed，281.19 s**；主 Agent 在开关下实测整套 **33/33 passed，317.39 s**（`guest_console_mutation` 45.4 s、`device_mutation` 40.5 s、`guest_runtime_mutation` 48.2 s、`guest_block_mutation` 151.0 s、`guest_m2a_combined_mutation` 3.7 s）——两次测量量级一致，差异来自机器负载。变异检查默认不注册，只为不让慢证据主导默认套件；合并前必须显式跑一次，见 [CONTRIBUTING](../CONTRIBUTING.md) 的「合并前检查清单」与「提交前总审核检查清单」。

变异检查的耗时有一半花在文件系统上：它的 `--work` 一度放在构建目录（WSL 的 Windows 挂载盘 drvfs），同一套变异体实测 366.7 s；把 `--work` 移到原生文件系统（`/tmp/yan-mutation`）后降到约 35～45 s。这是 drvfs 逐文件操作的代价，不是被测代码的差异。

立即数测试覆盖全部 4096 种编码；移位覆盖 0～31 及寄存器移位量高位屏蔽。十条寄存器运算各覆盖 32768 种 rd / rs1 / rs2 组合。固定向量和边界矩阵检查符号比较、算术回绕、逻辑运算与 AUIPC 当前 PC 语义。

控制转移测试覆盖 B 型全部 4096 种偏移、J 型各偏移位与边界、JALR 全部 4096 种立即数及目标低两位。检查条件真值、寄存器字段、目标对齐、地址回绕、返回地址和延迟到下一次取指的映射错误。

访存测试覆盖八条指令的全部 4096 种偏移、寄存器字段组合、符号边界、小端读写与截断、地址和 PC 回绕、RAM 首尾及错误状态保持。取指失败时无数据访问，加载到 x0 仍检查错误；Store 可覆盖已经取出的当前指令。

异常测试覆盖各原因码、mtval、入口状态、Host 错误隔离、嵌套异常、无效入口、六种 CSR 指令的寄存器组合和读写抑制、MRET 恢复及 Machine 复位。Guest 集成测试通过 CSR 指令配置入口，在 ECALL 后调整 mepc 并返回继续执行。

M 扩展测试覆盖四种乘法结果、四种除法和余数结果、零除数、`INT_MIN / -1`、全部寄存器字段及非法 `funct7` 编码。

镜像测试用手工构造的 ELF32 覆盖段映射、`.bss` 清零、符号查找、越界段与各种畸形头；差分比较测试覆盖相等、仅 PC 不同、首个不同寄存器定位、x0 归一化与报告格式。

中断测试分三层。CLINT 层覆盖复位值（mtimecmp 复位为 `UINT64_MAX`，避免复位即触发）、msip 位宽、mtimecmp 与 mtime 的高低半字独立写、离散 tick、`UINT64_MAX` 不触发、`mtime == mtimecmp` 恰好触发、deadline 为 `mtime + 1` 不触发、64 位加法回绕、区域边界与未对齐 / 未映射错误。PLIC 层覆盖 priority、pending（只读）、enable、threshold 的 MMIO 往返，source 0 保留，`priority > threshold` 的严格比较，priority 为 0 永不触发，claim 清除 pending 并置 in-service、claim 仲裁（最高优先级、同优先级取最小号）、claim 后 MEIP 撤销、complete 清除 in-service。CPU 层覆盖三种源写入 `mip` 的采样、`mie` 掩码截断、`mstatus.MIE` 与 `mie` 的联合屏蔽、原因码优先级、mcause 最高位、mepc 指向未执行的下一条指令、mtval 为 0、入口 mstatus 与 MRET 按 MPIE 恢复 MIE、中断在取指前判定因而优先于同一条指令的同步异常，并用固定机器码跑完整的设备 → 中断 → 处理程序 → MRET → 继续执行回路。PLIC 层另有电平网关的用例：线在 claim 之后保持 asserted 也不会重新 pending（in-flight 抑制），complete 时线仍 asserted 才重新 pending，线 deassert 则撤销尚未 claim 的请求。Machine 层覆盖设备连接 / 清理、未连接设备时拒绝服务、整机复位同时复位设备、两台机器设备互不影响、每步只推进一 tick；另有一例检查 MMIO 窗口只是数据映射，指令取指仍只认 RAM。

中断测试另做了一轮变异检查：在副本里注入 7 个缺陷——中断原因码优先级改成软件优先、中断的 mtval 填 PC、MTIP 的判据改成严格大于、PLIC 阈值比较改成不小于、claim 不清 pending、source 0 可被驱动电平、`mie` 写入不做掩码截断——`clint` / `plic` / `interrupt` 三组测试对每一个都报告失败，没有存活者。这一轮的 7 个缺陷针对的是旧网关；电平网关那一轮的变异检查（[0016](specs/0016-plic-gateway-and-irq-lines.md) E 节）由独立验证完成：对抗用例加 40000 步随机差分参考模型，唯一存活的变异由新增的边界用例闭合（该用例已进入 `plic` 组，见 [0016](specs/0016-plic-gateway-and-irq-lines.md) 测试计划的 A7）。这轮验证在仓库之外执行，仓库里没有对应脚本。工作区新增的 `tests/guest/run_device_mutation.sh`（注册为 `device_mutation`）对 `plic` 注入 5 个缺陷，全部被检出、没有存活者。

UART 组覆盖 [0015](specs/0015-uart-device.md) v3 的寄存器表与语义：复位值、保留位读 0、只读寄存器忽略写入、未连接时设备完全惰性（三位全 0、两个方向都返回 `YAN_UNAVAILABLE`）、已连接时正常收发、`TX_READY` 与写入接受判据一致（含"读到就绪之后 backend 撤销"这条竞态用例）、backend 缺任一回调即被拒、断开连接清接收状态、整机复位保留 backend、单字节接收缓冲（读走清 `RX_READY`、读空不改变状态、缓冲满时不覆盖旧值）、`IRQ_STATUS` 写 1 清除、窗口边界与未映射偏移、空指针与参数错误、两台 Machine 互不影响。另有两条走平台接线：`connected_uart_reports_and_transmits` 覆盖逐字节发送，`receive_interrupt_reaches_plic_source_two` 覆盖 `push_rx` → 采样 → PLIC source 2 → MEIP。该组 19 例在 Debug ASan/UBSan 与 Release 下全部通过。工作区另落了设备侧变异脚本 `tests/guest/run_device_mutation.sh`（注册为 `device_mutation`），对本组注入 10 个缺陷，全部被检出、没有存活者。

传输通道组覆盖 [0014](specs/0014-host-transport-channel.md)：标识寄存器恒定、`HOST_READY` 由配置推导、只读寄存器忽略写入、配置落位校验（2 的幂、下限、越出 RAM）、空环往返、满 / 空边界、环回绕与字节序、越界在 Host 记账处锁存首个错误、doorbell 通知已注册的 Host、`IRQ_STATUS` 写 1 清除、窗口与 Host 参数错误、中断线驱动 PLIC source 1、整机复位保留 Host 配置、两台 Machine 的通道互不影响。该组 14 例在 Debug ASan/UBSan 与 Release 下全部通过（上一轮 ASan 下两条用例未释放整机 RAM 的泄漏已随用例修复消失）。同一个 `device_mutation` 脚本对本组注入 12 个缺陷，全部被检出、没有存活者。

控制台与 `os/` 层：`os/console.c` 已实现并提交在 `feat/m1-device-channel`（尚未进 `main`），[0017](specs/0017-console-and-os-layout.md) 的 B 组自检（`tests/guest/console_check.c` 与 `run_console.sh`：11 个 scripted 场景加 6 个 `yan-run` 场景）与 C 组变异检查（10 个植入缺陷，规格要求至少 6 个）都已落地，Host terminal backend 一并完成，三组分别注册为 `guest_console` / `guest_console_mutation` / `guest_terminal`，都通过；`guest_console` 的 17 个场景全绿，`guest_console_mutation` 报 10 detected / 0 survived。0017 的 **A1 / A2 也已落地**：`tests/test_boot.c` 的 `guest_uart_view_matches_the_host` 与 `guest_plic_sources_match_the_host` 逐条比对 `os/platform.h` 与 `include/yan/uart.h` / `include/yan/machine.h` 的 UART 基址、五个偏移、三个状态位、两个中断位与两个 PLIC 源号（该文件现在 6 个用例）。

**默认路径的等价性与 golden 基准**。`yan_run` 迁到 `yan_machine_step` 后，默认路径（无 `--terminal`、transport 未配置）与迁移前逐步等价，理由不是一次性的字节比对，而是设备线的取值：`yan_uart_pending` 在未接 backend 时返回 false、`yan_transport_pending` 在未配置时返回 false，采样把两个源驱动为 deasserted，而 deasserted 只清 pending、不产生新中断（[0016](specs/0016-plic-gateway-and-irq-lines.md) 的网关表）。这条性质现在由 `guest_golden` 长期守住：它用固定探针跑默认路径，把 `--trace` 与 `--signature` 与基准工件逐字节比较（本机实测 trace 656 行、signature 16420 字节），默认行为一旦变化就必须被看见并复核，而不是事后发现。基准工件的生成方式与重生成条件见 [`tests/guest/golden/README.md`](../tests/guest/golden/README.md)。

**基准差点进不了提交**。`.gitignore` 里"验证产物不提交"的 `*.hex` / `*.jsonl` 与基准工件的扩展名撞车，两个基准文件一度被静默忽略，只剩 `README.md` 可提交；那样的后果是基准进不了仓库，`run_golden.sh` 在别的机器上因缺基准直接 `SKIP(77)`——一个看起来在守着、实际什么都没守的检查。`.gitignore` 现已用取反规则显式放行这两个文件。判断"某文件能否提交"要看 `git add --dry-run` 是否列出它，**不能只看 `git check-ignore` 的返回码**：命中取反规则时它也返回 0。

Guest 环境分两层。Host 层（`Boot`，始终运行、不需要交叉工具链）逐条比对 Guest 与 Host 的 CLINT / PLIC 设备常量、CSR 编号与 `mie` / `mstatus` 位（UART 常量比对属于 [0017](specs/0017-console-and-os-layout.md) 的 A1 / A2，尚未加入），检查陷阱帧的 17 个槽位互不重叠且帧长为 16 字节倍数，并让 CPU 执行 Guest 的 `sw` / `lw` 真正读写 CLINT 与 PLIC；另有启动契约：复位后无向量、`csrw mtvec` 只保留 31:2 位、`mstatus` 掩码行为与 Guest 启动假设一致。Guest 层（`guest_trap_env`）编译并运行一段自检程序，覆盖启动状态、向量安装、ECALL / EBREAK / 非法指令 / 非对齐访存四种同步异常走同一向量、MSIP 与 MTIP 的中断进入与返回、调用者保存寄存器跨陷阱不变、被中断指令按处理程序的决定重放或跳过，以及 CLINT / PLIC 的 Guest 访问。

Guest 层同样做了变异检查：在副本里注入 10 个缺陷（不清 MSIP、不 disarm MTIP、MTIP 未使能、不改 `mepc`、不装 `mtvec`、帧只压 4 字节、帧槽位与 `a4` 重叠、错误 CLINT 基址、错误 PLIC enable 偏移、`mtimecmp` 只写低半字），Guest 自检或 Host 测试对每一个都报告失败，没有存活者。第一轮还暴露出自检自身的漏洞：失败码 1 与「通过」的 `tohost = 1` 撞车，使 `no-mtvec` 变异体存活，修正为失败码最高位置 1 后才被检出。

### 外部验证层

以下结果来自外部工具链与参考模型，依赖缺失时对应的 CTest **不注册或报 SKIP**，从不显示为通过。

- **逐指令差分测试**：18 个 Guest 镜像（5 个手写源 × -O0 / -O2，加 8 个随机生成程序）与 NEMU riscv32 参考模型逐条比较全部一致，结束时整段 RAM 一致。
- **变异测试（DUT 侧）**：向副本注入 4 个已知缺陷——SLTI 有符号比较改无符号、JALR 不清 bit 0、DIV 除零结果改 0、LB 去符号扩展——差分测试对每一个都报告了不一致，并给出出错指令的 pc 与机器码。测试本身若放过任何一个即判失败。
- **变异测试（参考模型侧）**：把 NEMU 参考模型的 `slt` 改成无符号比较、重新构建共享对象，差分测试仍然报告不一致，而未变异时同一镜像通过。只改 DUT 只能证明工具有检测力；改参考模型才能证明比较真的读取了参考状态。
- **官方 riscv-tests**：`rv32ui` 与 `rv32um` 共 50 例，49 例通过，1 例显式 SKIP（`rv32ui-p-ma_data` 要求非对齐访存成功，而 Yan 平台按设计拒绝）。
- **官方 ACT4 测试语料**：`riscv-arch-test` 的 `rv32i/I` 与 `rv32i/M` 共 47 例，其中 40 例的 DUT 签名与 Sail 参考模型的签名逐字节相同，0 例不同，7 例 SKIP。7 例全部是 `I-beq/bge/bgeu/blt/bltu/bne/jal` 的分支与跳转用例，它们故意构造未对齐目标并期望陷阱处理器接管；框架把陷阱处理器的实例化放在 `STANDARD_SM_SUPPORTED` 之内，而该开关的前提是 `medeleg` / `mideleg` 委托、PMP 与 S-mode，YanOS 都没有，所以两侧都落到地址 0 并报「possible trap loop」，脚本据此报 SKIP 而不报通过。`mie` / `mip` 与 CLINT / PLIC 已实现，但语料里**没有任何用例调用中断宏**（`RVMODEL_SET/CLR_MEXT_INT`、`RVMODEL_SET/CLR_MSW_INT`、`RVMODEL_MSIP_ADDRESS`、`RVMODEL_MTIME_ADDRESS` 在 `tests/rv32i/I` 与 `tests/rv32i/M` 中出现 0 次），因此本阶段交付的是接口而不是 ACT4 中断通过数。脚本另有两项配置检查：DUT 头声明的 CLINT 地址必须与框架 `sail_macros.h` 的有效地址一致（探针汇编失败即 FAIL），以及 DUT 中断宏守卫确实被框架覆盖。这一层使用官方测试源与官方参考模型，但不使用 ACT4 自带的构建系统。
- **已知限制（既有设计，非本轮引入）：ACT4 脚本把"两侧都没出签名"记成 SKIP，因此部分跳过仍可能整体通过**。`tests/official/run_act4.sh:205-211` 在 Sail 与 DUT **都**没有产生签名时按"用例需要陷阱处理器"计入 `skipped`；而整体判定是 `[ "$differed" -eq 0 ] && [ "$matched" -gt 0 ]`（`:239`），只有在**全部**跳过（`matched = 0`）时才 fail-closed。**事实**：单看一条用例无法区分"DUT 行为不对"与"该用例需要陷阱处理器"——两侧都拒绝同一镜像时证据是一样的。**代价**：在真有 ACT4 检出的机器上，它可能掩盖"某几个用例的 DUT 行为不对"，只表现为跳过数偏多。**触发条件**：配置了 `YAN_RISCV_ARCH_TEST_DIR` 且部分用例未出签名（本机没有 ACT4 检出，该脚本根本不会注册，所以本机遇不到）。**候选动作**：下一阶段真正跑官方语料时，把它改成"跳过比例超过阈值即 FAIL"，并**在能验证的机器上**落笔——按项目纪律，未验证的改动不进仓库，所以本轮不修。
- **签名比对**：8 个镜像的签名与 Sail（第三方参考模型）逐字节相同，签名区大小 256～17184 字节。
- **Guest trap 环境**：编译 `tests/guest/mtrap_entry.S`、`mtrap.c`、`trap_env.c` 并由 `yan_run` 执行，Guest 自检的每一项都通过（退出码 0）。该层只用交叉工具链与 DUT，不需要参考模型，因为陷阱与中断语义不在参考模型范围内。

### 覆盖边界

- 差分测试比较 PC、32 个通用寄存器与结束时的整段 RAM；NEMU riscv32 参考状态里没有 CSR 字段，因此 `mstatus`、`mtvec`、`mscratch`、`mepc`、`mcause`、`mtval`、`mie`、`mip` 与 trap / MRET / 中断语义**不在差分测试覆盖范围内**，含这些指令的 Guest 不适用于该层。差分执行器不连接 CLINT / PLIC，中断线恒为低。
- 参考模型由本仓库补全（上游对应文件是留白桩），与 DUT 同作者，证明的是两份实现一致，不等同第三方模型提供的证据；第三方证据来自官方 `riscv-tests` 与 Sail 签名比对，二者都只覆盖用户态 RV32IM。
- Guest trap 环境由自检程序验证，证据来自本仓库：它证明陷阱路径在**这台**实现上按规格工作，不构成与外部模型的一致性证据。外部中断（MEIP）无法从 Guest 侧驱动——PLIC 没有 Guest 可写的源寄存器，源线只能由平台按设备电平用 `yan_plic_set_level` 驱动，而两条设备线的置位都由 Host 侧动作触发（`yan_uart_push_rx`、Host 写入传输环）——因此 Guest 自检只覆盖 MSIP 与 MTIP 的进入 / 返回。Host 触发的 MEIP 投递由 `Interrupt` 那组 Host 测试覆盖；UART 接收线的整条路径（`push_rx` → 采样 → PLIC source 2 → MEIP）另由 UART 组的 `receive_interrupt_reaches_plic_source_two` 覆盖。
- `yan_run` 现在按平台语义映射四个设备窗口并每条指令推进一次 `mtime`，`yan_difftest` 不映射设备、不推进时间。同一镜像在两个执行器下若读取 `mtime` 会得到不同结果，因此含设备访问的 Guest 只适用于 `yan_run`，这一条已在工具注释与规格里写明。

Debug 启用 AddressSanitizer 和 UndefinedBehaviorSanitizer。0030的JSON编码分配（16个注入点）与结果收集缓冲，以及0031 reply的32个限定注入点（list/status-success/tool-error）已通过分配失败注入验证；其余内存分配失败分支尚未完成全面故障注入。

CI 覆盖 Linux Debug 检测构建、Linux Release 和 Windows Debug。外部验证层需要 NEMU 参考模型与 RISC-V 工具链，暂不在 CI 中运行，因此不对外部层做持续集成结论。各任务的运行结果与审查状态见 [Pull Requests](https://github.com/YanBo-maker/YanOS/pulls)。

## 下一步

0033已完成本机实现与验证，下一步整理提交与PR供维护者审查，远端CI须按实际提交核验；未经项目所有者批准不合入main。后续新能力另行对齐。

0029已交付main，历史验收与运行入口保持。0030已交付main，历史验收与运行入口保持。0031实现、I8修后完整复验、原独立角色必要复核与九项总审已完成，已获项目所有者批准并经PR #34合入main（a9a1e9c）。0031供阅读与运行；0032规格已提交，纯格式/只读服务局部实现与定向验证已完成；新Guest健康/故障/API及全量默认已通过，统一17实际组终局亦已通过；独立第3轮已恢复完成集成技术审核，第4轮精确树冻结对齐及唯一机械finding修后复核已正式通过，9b59954精确树九审、功能11b0c247提交及PR #36建立均已完成，对应功能head三项远端默认CI已通过，最终head b58432b三项远端默认CI亦通过，项目所有者已批准PR #36合入main（d8804be）。0032供阅读运行，下一能力另行对齐；交付/验证/合入分别记录，学习理解仍由项目所有者判断。

### 历史推进记录（M1a / M2a）

以下保留当时的分支、计数与待办，后续记录中的修复和裁定取代早期状态；它们不描述当前工作树。

完成 M1a 的收口：`feat/m1-device-channel` 上的 11 条提交（`d612bec..8a8c8c1`）已经推送，但它们**不在任何 PR 里**——PR #13 在 2026-09-20 19:06 以 `fa7af56`（`os/` 骨架那一提交）为头被合入 `main`（merge commit `03f5b80`），GitHub 因此不再推进 `refs/pull/13/head`。下一步是**为这 11 条提交开一个新的 PR** 交项目所有者审阅；`main` 目前只含到 `fa7af56`，本文记录的设备、控制台与 golden 都还只在任务分支上。

**M2a 的实现已在分支 `feat/m2a-block-and-runtime` 上收口**（自 `e5ae493` 切出，9 条提交 `71769c9..65d22bb`，已推送，远端 ref `65d22bb`；工作区干净）。**PR 尚未创建**——需要项目所有者在 GitHub 上新建，堆叠目标为 `feat/m1-device-channel`；在此之前 M2a 的实现只存在于该分支上。提交后复核（总审核角色独立执行，不采信执行方数字）：只有 `CMakeLists.txt`（4 条）与 `tools/yan_run.c`（2 条）出现在多条提交里，正是设计的 hunk 级拆分；`1e83dc5` 的 `yan_run.c` 里 `yan_transport_host_readable` 出现 0 次（边沿版），`2dffc6b` 的 diff 恰好只有门铃那一处；注册名逐条递进（`1e83dc5` 无新注册 → `d18aacb` `guest_block` → `6600c61` `guest_runtime` → `4347e8e` `guest_m2a_combined`）；`git diff --stat e5ae493..HEAD -- 0005/0006/0007/0008/0012` 为空；文档只出现在第 1 条（规格）与第 9 条（README/STATUS/CONTRIBUTING/0011）；并用 `git archive` 取出两个快照独立复跑：**第 6 条树上 28 组里恰好只红 `guest_m2a_combined`**，**第 7 条树上 28/28 全绿**——"预期失败 → 修复转绿"的教学结构成立。**记账**：第 3 条（`feat(host)`）的提交信息里"当门铃响起时服务一次"描述的是**该提交当时的边沿行为**，不是最终设计；这一决定的缺陷与修复见第 7 条（`fix(host)`），两者在历史里成对存在。主 Agent 决定**不改写提交信息**（reword 会重写其后全部哈希、让本页记录的提交号与远端 ref 失效），因此把导航记在这里：读者从本页即可知道"边沿 → 电平"是一个被记录下来的演进，而不是漏掉的旧说法。

开始 M2a：[0018](specs/0018-block-protocol.md) 与 [0019](specs/0019-cooperative-runtime.md) 的规格已经锁定，实现按它们的 IMPLE PLAN 推进——先扩展 `os/platform.h`（通道寄存器与 PLIC 访问器）与 `tests/test_boot.c` 的防漂移比对，再做块协议的帧层与协作式运行时。0019 里记录了一笔已知债务：树里会同时存在 `tests/guest/mtrap_entry.S` 与 `os/trap_entry.S` 两份陷阱入口，合并成一份的条件写在那一节。

架构前置第一块（`os/platform.h` 的通道与 PLIC 视图 + `test_boot.c` 的比对）已经落地并验证：常量与 `include/yan/transport.h` / `include/yan/interrupt.h` 一一对应（只差 Host 侧的 `YAN_TRANSPORT_MIN_RING_SIZE`，那是配置校验用的常量，Guest 侧不需要）；只有 `G2H_HEAD`（Guest 生产）与 `H2G_TAIL`（Guest 消费）带 setter，Host 驱动的 `G2H_TAIL` / `H2G_HEAD` **故意没有 setter**，让"写了被忽略"这件事在接口上就不存在；流控封装在两个方向都是全有全无。实测 `test_boot` 8 个用例、全量 27/27。

同期登记两处**规格空档**（不改规格，按 IMPLE 级记录，供实现与验证遵循）：
- **`mie.MEIE` 由谁置位**：0019 把 IRQ route 列为调用方责任，但只枚举了设备 `IRQ_ENABLE` 与 PLIC 的 enable / priority / threshold 两级，漏了 CPU 一级。主 Agent 的裁定是：`yan_os_sched_run()` 入口置 `mie |= MEIE` 并使能 `mstatus.MIE`——依据是那一节的枚举**没有**把 CPU 一级交给调用方。这是填补空档、不动接口与不变量。**实现已经依赖这条裁定**：`os/task.c:80` 定义 `YAN_OS_MIE_MEIE`（`0x800`）、`:212` 在调度器入口 `csrs mie`、`tests/guest/runtime_check.c:66` 还有 `RT_FAIL_MEIE_OFF` 断言。**若项目所有者否决，运行时代码与测试都要改**，不是只改文档。
- **错误响应的集成不变量**：0018 要求 `status != 0` 时 `count = 0`，Guest 帧层又按 `count` 计算期望字节数；两者只有 Host 真的写 `count = 0` 时才自洽。**不变量本身成立且已被实现、也被两个 drive 的断言覆盖**：Host 不得发出 `status != 0` 且 `count != 0` 的响应。**但它的后果不是 Guest 挂起**：`os/block.c:229-238` 对非 OK 状态把期望载荷置 0，因此 Guest 会正常交付那个失败头、由调用方自己的检查抓到（实测 `:FAIL: fault: a failed read completes no blocks: expected 0, got 1`）。原文的"挂起"推断有误（主 Agent 用推断代替了实测，已认领并更正）；**验证方仍必须断言 Host 从不发出 `status != 0` 且 `count != 0` 的响应**，这不是规格改动，是验证要求。

协作式运行时的实现已落地并自测通过，本机独立复跑（我另建工作目录）结果一致：自检 **11/11 场景通过**，变异检查 **6 detected / 0 survived**，且 `os/task.c` 的 md5 在变异前后相同（脚本自己复原）。随后一轮**全新上下文、证伪导向**的独立验证在实现侧**未能推翻任何结论**：等价变异体（私下植入两支、11 场景全 PASS，且 `objcopy -O binary --only-section=.text` 后变异体与原件的 `.text` md5 相同——编译器已折叠不可达分支）、陷阱帧（自写探针逐寄存器确认 16 个 caller-saved 全保住；逐个删除 `sw` 的负控 16/16 被抓）、注入时点（反汇编确认落点并做 2×2 对照：窗口内变异体死、窗口外存活）。该轮同时**打回了验证门禁**，见下面那一条。块协议侧：门禁经发现者复验通过（六条打回项 CONFIRMED FIXED、14/14 变异体带 `:FAIL:` 证据），但**随后新挖出的 5 条未修完**，且 `SKIP_RETURN_CODE 77` 的洞正在全仓统一修；因此**本文不记为已验证，也不引用任何"存活 0"**。运行时侧门禁修复已交付并复验，组合面另发现并修复了 F1 死锁。**计数**：`guest_m2a_combined` 与 `guest_m2a_combined_mutation` 已注册（前者在第二个任务腾空响应环、全程不响铃，因此它同时是 `yan_run` 门铃处理的回归；后者的 `fake-wait` 变异能通过全部功能检查，只有阻塞窗口那条断言能把它分开，见 `CMakeLists.txt` 的两处注释）。实测：默认套件 **28 组**（`guest_m2a_combined` = #28，本机 1.86 s 绿）、开 `-DYAN_ENABLE_MUTATION_TESTS=ON` **33 组**；我在自己的全新构建目录里复跑 `ctest -N` 得到同样的 28 / 33，**先前写的 29 是把两个新用例都算进了默认套件，已更正**。**口径可复现**：本机 `build/` 是各构建目录的容器（`build/arch-m2a` 是主 Agent 的隔离目录，其余为各 Agent 的目录），上面的数字在隔离目录与我这边的全新目录中各得一次，结论一致。以下条目是需要留档的裁定与实测：

- **等价变异体（不可杀，必须证明而不是声称）**：0019 的 C 组第 4 条把"`switch_to` 之后不恢复中断状态"写成"无条件置 1 **或** 无条件清 0"，但**"无条件置 1"是等价变异体**：`os/task.c:396` 的 `previous` 是 `const`（`csrrci` 读并清之后**紧接** `if (previous == 0) panic`），因此此后它恒为 `YAN_OS_MSTATUS_MIE`（`0x8`）；两处 `yan_os_irq_restore(previous)`（`:417` 提前返回、`:439` 正常路径）只有置位分支可达，于是"恢复保存值"与"无条件置 1"生成完全相同的指令序列。**不存在**能区分二者的合规测试，除非删掉规格强制的前置条件检查——而 0019 自己已经写明"有了这条，save/restore 的两端就是同一个值"。**裁定**：只构造可杀的那一支（脚本里的 `restore-after-switch-clears`），不构造违背后置条件的测试去凑杀掉数、不削弱前置条件检查；存活者仍为 **0**，但该条**单列**为"等价变异体 + 证明"。口径：**每个非等价变异体都必须被杀死；"等价"必须被证明。** 规格措辞的修改（C 组第 4 条只列可杀的那一支）属语义性修改，**待项目所有者裁定后**由总审核角色落笔，裁定前不改 0019。
- **运行时并不依赖 `os/console.c`**（更正实现方报告里"必须追加 `console.c` 否则无法链接"的说法）：`os/task.c:131-133` 对 `tohost` 与 `yan_os_console_puts` / `putc` 都是 weak 声明（`:5` 先包含 `console.h` 再重声明，**顺序必需**——重声明若挪到首次调用之后，引用会退回强引用、静默失去该性质）。本机独立复现：镜像**不含** `console.c` 时链接 rc=0，运行得到 `the Guest reported failure code 2147483650`（= `0x80000000|2`，`INTERRUPTS_DISABLED`）after 36 instructions。`console.c` 的唯一作用是让 panic 的诊断行可观测，与 0019 panic 一节的措辞一致。
- **验证门禁的判据（项目级教训，本轮由独立验证打回）**：变异检查**只认断言失败**。脚本层的 timeout、信号死亡、sanitizer 报告、构建失败一律归 harness error / INCONCLUSIVE，不能计成"检出"——否则一个把测试挂死或打崩的变异体会被记成被杀掉，门禁就成了空转。同仓 `tests/guest/run_device_mutation.sh:1174` 的 `failure_kind()` 是既有正确形态（`:1254` 只把 `assertion` 记为检出）；`run_runtime.sh` 一度在 `case "$status"` 之前先比对注入计数，于是"纯挂起/纯崩溃"也能落进检出——已打回修正，并要补 baseline 守卫。**注意：当前 6 个运行时变异体的裁定仍成立**（验证方逐个核过每个至少有一条真断言型检出），被推翻的是门禁本身。**在门禁修好并重跑之前，不要引用任何"存活 0"作为证据。**
- **附带事实（影响 SKIP 的可达性）**：`CMakeLists.txt:101-102` 先 `unset(YAN_RISCV_GCC CACHE)` 再 `find_program`，所有 Guest 侧测试的注册都挂在 `YAN_RISCV_GCC` 上，因此**缺工具链时测试根本不注册**；`SKIP_RETURN_CODE 77` 只在"配置时有工具链、运行时缺依赖"时才可达。
**规格锁定后被修正（三项，均经项目所有者批准）**：

1. **0018 §整帧原子性 规则 2 的取模基准**：原文 `(H2G_HEAD + i) % RING_SIZE`，**改为 `(H2G_TAIL + i) % RING_SIZE`**，并补上理由（消费侧的读位置是消费者的读指针）。证据：三方独立确认（实现方提出、总监督复核 `os/block.c:45` 与 `tools/host_block.c:285` 两侧都按消费位置取模、独立验证 Agent 复现）；反例是 `RING = 8192`、`TAIL = 0`、发布完整 16 字节后 `HEAD = 16`，字面公式会读 16..31 而不是 0..15，半帧（`HEAD = 8`）时更会读到 8 个未发布字节；实测按字面实现后 **12/18 行变红**（capacity 行 `:FAIL: … expected 0, got 4294967293`）。**归属：主 Agent 在锁定前的漏检**（他逐行读过 0018 却没发现这一处）。
2. **0018 §发送前流控 补读侧上界**：读的响应帧是 `16 + count × 4096`，因此 `RING_SIZE = 8192` 时读与写的 `count` 上界都是 1；不补写会让读者以为读没有上界。实现取显式失败（Guest 层 `max_count` 拒绝且不写一字节；Host 对"响应放不下"的读回 status 1）。
3. **0019 VERIFY C 组第 4 条只列可杀的那一支**：清单里保留"无条件清 0"，"无条件置 1"移出并指向本页的等价性证明。依据是**双人独立确认**——实现方植入两支跑 11 场景全 PASS；独立验证 Agent 用更强证据：`objcopy -O binary --only-section=.text` 后**变异体与原件的 `.text` md5 完全相同**（GCC 已证明 `previous == 8` 并折叠掉不可达分支），8 个攻击面全部失败；规格 0019 自身在 save/restore 一节末句已自认"两端就是同一个值"。

- **门禁纪律一：检出必须指向至少一条 `:FAIL:`**（块协议门禁被 4 个元变异体证伪）。最严重的一条是**零行为变化**：只在 pump 里加一行 `fputs(..., stderr)`，就被判成 `detected by unit (wrote to standard error)`，而 unit 日志是 `266 check(s), 0 failed`——**一个什么都不改的变异体会被记成被杀掉，而 sanitizer 报告走的正是这条路径**。另三条：纯崩溃（exit 139）、fixture abort（exit 2）、Guest 陷阱晚于全部检查通过（`tohost != 1` 被一律映射成"Guest check failed"）。**纪律**：非零退出码、stderr 非空、信号死亡、sanitizer 报告、fixture abort **都不得**产出检出；Guest 侧必须把"陷阱"与"检查失败"分开。附带事实：Host unit 这条路径**没有内建超时**，会挂死，唯一上界是 CTest 的 900 s。
- **门禁纪律二：`SKIP_RETURN_CODE 77` 不得由"被测实现缺失"可达**。实测：把 `os/block.c` 移走 → 两个块脚本都退 **77**，CTest 记 `***Skipped` 并报 `100% tests passed, 0 tests failed`——**删掉被测实现反而是全绿**。对照 `run_runtime.sh` 在移走 `os/task.c` 时退 **1**（正确）。**纪律**：77 只允许表示"缺工具链或宿主依赖"；被测实现缺失必须硬失败。全仓 Guest 脚本的 77 语义审计正在进行，**结论出来之前不得声称"全部套件的 77 语义已核对"**。
- **实现缺陷（修复中，不要写成已修复）**：`tools/host_block.c:326-330` 在"回复放得下"检查与 publish **之前**就清了 `fail_next`，于是"环里放不下回复"时**注入的 status 2 被吞、下一次请求反而成功**（探针：`call 1: answered=0 served=0 fail_next=0` → `call 2: … status=0`），违反 `tools/host_block.h` 的文档语义。已打回，要求把清除时机移到 publish 成功之后并加用例钉住。
- **两处低优先项**：`os/block.h` 关于 `__ashldi3` 的注释把"依赖优化档"写成了无条件事实（实测本项目的 Guest 口径 `-O2` 下 GCC 开放编码 64 位变量位移，`-Os` 才引 `__ashldi3`）；以及一处**接口缺口（非违规）**——`os/platform.h` 只有 `push` / `pop`、没有非消费式的 peek，因此环内取模与基址算术在 `os/block.c:45` 与 `tools/host_block.c:285` **各写了一份**，不违反 0014 的"位置推进只走 push/pop"，但两份算术是重复的，登记为已知缺口。
- **组合面才发现的一个真缺陷（F1 死锁，已修）**：门铃是**边沿**，而"我有一个答不了的请求"是**电平**。泵在回复放不下时 `break` 且不消费请求，但边沿已被消费；此时 Guest 已阻塞在 `wait` 里、不会再次响铃 ⇒ **已 accept 的请求被永久搁置**。修法是把服务条件由 `doorbell_rung` 改成 `doorbell_rung || yan_transport_host_readable(&machine.transport) > 0`（请求环里还有未消费字节就重试），让门铃回到"通知"的本义。**关键点：规格里没有任何一条禁止它，两个组件各自测也都测不出来**——只有组合用例能发现，这是"集成必须真的做"的实证。
- **修好之后组合用例反而红了（反直觉但正确）**：它原来的"阻塞窗口"建立在那个 bug 之上（"A 取走第一个响应腾出空间 → 立刻 wait"，旧边沿行为下泵不会自己重试，predicate 必假）。修复后泵会自己补答，A 走到 `wait` 时 predicate 已真，走规格第 2 步的快速路径。**合法的窗口**是"A 在回复放不下时就阻塞、空间由**另一个任务**在 A 已阻塞之后腾出"；用例已按此重构，并做反向验证：把泵改回边沿触发 ⇒ 新用例 `INCONCLUSIVE combined case: no verdict within 3000000 instructions` ⇒ **证明它确实是该修复的回归测试**。重构后的 Guest 镜像里 `yan_os_transport_doorbell` 出现 **0** 次（窗口释放全程不靠响铃），`polls == 1` 判据保留，`fake-wait` 变异仍被杀死（`polls = 34`，且**全部功能检查都通过**——只有这条判据能区分）。
- **组合面的两条覆盖事实（供将来别高估覆盖）**：严格交替的驱动在生产泵下**永远不会真正阻塞**（响应在门铃后一条指令内 publish，打印 `sequential-waits idle_ticks=0`，另一个任务一次都没被调度），阻塞路径只能靠流控背压或更慢的 host 覆盖；**残余（非 API 可达）**——Guest 若绕过 framing 层直接用 `yan_os_transport_h2g_pop` 弹出非帧对齐的字节数，可把响应环永久顶在 ≥ 4080 已用，使排队的读永远答不出（`take` 不走这条路：要么整帧成功、要么完全不消费，畸形帧按帧长丢弃）。因此登记一条约束：**framing 层是唯一受支持的消费者**。另记一条成本项（非缺陷）：Guest 永不排空时，泵每个指令边界做 O(16) 的无效重试直到步数上限（实测 3M 步约 0.7 s），不饿死终端轮询或 Guest。
- **0018 门禁：发现者复验通过，随后又挖出 5 条（已派单，未修完）**。复验结论：六条打回项全部 CONFIRMED FIXED；14/14 变异体各自带 `:FAIL:` 证据；6 条永久负控（含"零行为变化"那条）全部 behaved；`fail_next` 已修（探针 `call 1: fail_next=1` → `call 2: status=2`）并有用例加变异体双重钉住。新 5 条：门禁 mutant→drive 映射缺口（**一个真的跨回绕缺陷因此 SURVIVED，而同一缺陷用 guest drive 跑就能被杀**——是门禁表格接不到）、`run_block.sh` 在执行器不支持 `--disk` 时仍 exit 0 报 PASS、陷阱级联需要新增 `DETECTED (trap cascade)` 类（陷阱 + Guest 自身 `:FAIL:` 计检出并标注；陷阱 + 0 条 `:FAIL:` 仍 INCONCLUSIVE）、`available < 16` 这条规格正文条款不该有"删掉还全绿"的用例集、`os/platform.h` 加变异接缝。**修复完成前不写成已修**。
- **`SKIP_RETURN_CODE 77` 的洞正在全仓统一修**：口径是——移走被测实现 / 测试程序 / 基线 → **非 0 非 77** 并打印 `FAIL the source under test is missing: <路径>`；移走仓库外依赖 → 仍 77；改完在完好树上必须仍全绿。**正当 77 只允许**：交叉工具链、`timeout(1)` / `nm` / `cmake` / `python3` 等宿主工具、Unity 检出、外部参考模型（NEMU 源与 `.so`）；数据类基线（如 `tests/guest/golden/probe.trace.jsonl`）默认缺失即硬失败。**这条洞自 M1 起就存在**，意味着此前"全绿"的说法对这 12 个用例是不成立的——不是某次改动的回归。
- **77 修复第二轮（清单外的 4 个洞）已交付，主 Agent 已批准其判定顺序**：46 用例的审计结果为 **BEFORE 10×rc0 / 2×rc1 / 34×rc77 → AFTER 11×rc0 / 22×rc1 / 13×rc77**，22 处变化**全部是 77→1**，13 条正当 77 保留。它把判定顺序改成"**外部依赖先判（77）→ 仓内产物后判（1）**"，并明确声明这是**语义性决定**、两个方向都测过；主 Agent 批准的理由是：本机没有 Sail / ACT4 / riscv-tests 时仍必须是 77，而"外部在、仓内产物缺"从 77 变 1——正是要封的洞。
- **一条未被触发的静默通过路径（已修）**：`run_runtime.sh` 的 `unrunnable` 计数器在 PENDING 之后仍打印 PASS 并 exit 0；已改为 FAIL + exit 1。它此前**从未被触发过**，所以既没有掩盖过失败，也没有在日志里留下痕迹——登记它是为了说明"打印 PASS 且 exit 0"本身也需要判据，不能只看输出。
- **规格列举之外的 panic 条件（加法式行为）**：运行时另加了 `UNEXPECTED_TRAP`（同步异常、或非 MEIP 的 cause）、`UNSERVICED_SOURCE`、`NO_TASK`、`EVENT_RANGE`、`PREDICATE`、`EXIT_RETURNED`。0019 那一节的措辞是"下列情形是编程错误"（举例非穷举），因此这些加法式条件站得住，其中 `UNSERVICED_SOURCE` 与 0016 的电平语义一致。**未来影响**：`UNEXPECTED_TRAP` 意味着将来把 `ecall` 用作系统调用入口时必须改这一处。

接入 ACT4 自带的构建系统（`testplans`、UDB 配置与框架的 RVMODEL 生成），让参考模型的期望结果在构建期编译进自检 ELF，从而把当前依赖签名比对与 SKIP 的 7 个异常相关测试也纳入；这需要先补齐 `medeleg` / `mideleg` 与异常委托，或为框架提供一条不经过它们的 M-mode 启动路径。CLINT / PLIC 的寄存器与 Guest 侧陷阱环境已经存在，地址映射也已与框架核对过；剩下的是框架启动路径依赖的委托与 PMP 状态，以及语料中尚不存在的中断用例。

已实现 40 条 RV32I 基础指令的功能路径、八条 RV32M 指令、CSR 指令和 MRET。单步返回 YAN_OK 表示正常完成，YAN_TRAP 表示已进入 Guest 异常或中断；Host 参数和对象状态错误仍直接返回。Bus、RAM 与独立取指接口保留原有错误语义。

中断与陷阱目前只覆盖单 hart、M-mode、直接入口与非抢占的固定优先级：没有 S/U 模式，没有 `medeleg` / `mideleg` 委托，没有 `mtvec` 向量模式，没有中断嵌套，PLIC 只有一个 M-mode context，CLINT 只有 hart 0 的 msip / mtimecmp。Guest 已有协作式任务调度；系统调用 ABI、进程、页表与抢占式调度尚未实现。也未完成完整 ISA / 特权架构符合性验收。陷阱与中断语义没有参考模型可比较，证据来自本仓库的模块测试与 Guest 自检，属于已知边界而非已验收能力。两个设备（UART、传输通道）同样没有外部参考模型可比，证据只来自本仓库的模块测试；控制台与 `os/` 层只有 Guest 侧自检与变异检查，同样没有外部参考模型。

## 规格锁定后的修正

2026-10-03：0018 原文“v1 的失败是全有全无”保留；补充响应语义与介质状态的边界及 0020 链接。依据为项目所有者在本会话对“成功前刷新、失败后停用、失败写不承诺回滚”方案的“可以”批准；由总审核角色落笔。0018 未改变帧格式或 status 值，文件后端的恢复规则在 0020 定义。

2026-10-03：0021 锁定后补充 read/list 双输出不得彼此重叠，属于经批准的接口语义修正。原文“所有输入、输出缓冲与输出参数不得与 YanFs context（包括 metadata/scratch）重叠”保留，但它没有约束两个输出彼此重叠；原有 read 前缀计数与 list 文件信息、下一槽要求也保留。实际冲突输入是 read_bytes 指向 out：读取四字节 `ABCD` 时，同一地址无法同时保存 `ABCD` 和数值 4；list 的 cursor 指向 info.size_bytes 时，大小 5 的文件位于槽 0，同一字段无法同时保存大小 5 和下一槽 1。总审核发现并报告这两项规格遗漏，主 Agent 向项目所有者提出补充裁定。

新条款禁止 read 的 length 字节内容输出与四字节字数输出重叠，以及整个 YanFsInfo 与四字节 cursor 输出重叠；可检测重叠返回 INVALID，不进行 I/O。read 的有效且非 context 别名字数输出清零，list 两输出保持不变；既定状态检查优先级不变。批准依据为项目所有者本轮明确回复：“read 的内容与字节数输出、list 的文件信息与下一项位置输出，均不得彼此重叠；可检测重叠返回 INVALID，不进行 I/O。read 的有效字节数输出清零，list 的输出保持不变。”由总审核角色落笔，VERIFY 已增加完全/部分重叠和不重叠边界验收计划。

补充规格时的状态原文保留：“实现修正与执行验证仍待完成，此次规格修正不表示 YanFS 已通过。”此句描述2026-10-03补充条款当时的状态，已由同日YanFS交付验证取代。实现与永久测试已随 `24b80bb` 落地；2026-10-05总审核用当前源码严格C17、ASan/UBSan独立编译运行核心72例，0失败、0忽略。read/list重叠拒绝、字数清零、list输出保持、无I/O及不重叠/零长度用例均通过；这是本次补充的复核证据，不代替全量回归或用户审查。

## 待定设计

- 后续 RISC-V 指令、特权机制与设备的分阶段支持范围。
- ACT4 自带构建系统、UDB配置与框架生成RVMODEL的接入方式。
- YanFS 后续格式演进、事务恢复与层次目录；初版语义已由 0021 锁定。
- 项目许可证。

## 归档：2026-10-20 替换前的「当前阶段」

[0034](specs/0034-ci-guest-tests-and-status-archive.md) 已批准（2026-10-19）。R1–R5 已随 [PR #43](https://github.com/YanBo-maker/YanOS/pull/43) 合入 main（41b83b5，提交 e483bf9）。两个 ubuntu-22.04 任务用 apt 安装 `gcc-riscv64-linux-gnu`，并以 `-DYAN_BUILD_TOOLS=ON -DYAN_RISCV_PREFIX=riscv64-linux-gnu-` 配置。`YAN_RISCV_GCC` 不是可执行路径，或 `ctest -N -R '^guest_'` 为 0 时，任务在测试前失败。Linux 的 ctest 输出经 `tee` 记入日志，出现 `(Skipped)` 则失败。windows-2022 仍只做 Debug，配置、构建和 `ctest` 命令与 PR #43 之前相同，不安装 RISC-V 工具链。

合入后 main 的 [Actions 39339094819](https://github.com/YanBo-maker/YanOS/actions/runs/39339094819) 三项成功。安装包为 `gcc-11-riscv64-linux-gnu 11.4.0-1ubuntu1~22.04cross1`。该次运行的配置日志写明差分测试未注册（参考模型路径为空）。`YAN_ENABLE_MUTATION_TESTS` 与 `YAN_BUILD_SEMANTIC` 不在这套 CI 里。

[0033](specs/0033-block-mcp-navigation.md) 的四个只读块工具已随 [PR #38](https://github.com/YanBo-maker/YanOS/pull/38) 合入 main（75e057a）。各阶段验证明细在对应规格的 VERIFY 执行记录，不在本页展开。


## 0036-R8 开始复核前的当前阶段（2026-10-21）

[0036](specs/0036-yanfs-multi-block-directory.md) 已批准（2026-10-20），进行中。PR1（R1+R2，[PR #62](https://github.com/YanBo-maker/YanOS/pull/62)）：`yan_mkfs` 新增 `--files N`（N=64·D−1，D=1..64；N=63 写 v1，N>63 写 version 2 多块目录，D>1 时 `--blocks` 必须大于 D），YanFS 核心能挂载并读写 v1 和 v2。PR2a（[PR #70](https://github.com/YanBo-maker/YanOS/pull/70)）：终端 Guest 改为 probe + arena + `yan_fs_init_directory` 启动；`yan_run` 缺省 RAM 改为 64 MiB，ring 基址 0x83FFC000。PR2b：`--files` 缺省改为 1023；终端与 `note_write`、`semantic_posix` 按镜像的 D/N 从 arena 或 calloc 分配服务表，v1 和任意 N 的 v2 都可挂载，临时 `ERROR CAPACITY` 守卫已删除；语义检索和 MCP 检索工具（经 `host/semantic_corpus.c`）仍只接受 slot < 63 的文件，遇到 slot ≥ 63 的文件返回 CORRUPT，完整支持 v2 要等 0036-R6（PR4）；R3-AC1 的 arena 实测和 R3-AC2 的 32 MiB 预算由 CI 测试覆盖。`yan_run` 的「加载段多于 16 个」拒绝只对导出 arena 符号的 ELF 生效；两个符号都不导出的 ELF 不做该检查，照常运行。R5-AC1 的 5×10⁷ 步数上限保留在 0036（#70 裁定），由 PR2b 之后的 PR3（0036-R8）达标；PR #70 记录的 N=1023 实测步数是 R8 的改动前基线。

[0035](specs/0035-agent-writable-knowledge.md) 的规格头仍是 Approved（2026-10-20）。Host 侧镜像旁锁与原子写已随 [PR #52](https://github.com/YanBo-maker/YanOS/pull/52) 合入 main（4af3cfd）。`yanos_note_create`、`yanos_note_replace` 与 `--allow-write` 已随 [PR #55](https://github.com/YanBo-maker/YanOS/pull/55) 合入 main（2921fed）。`serverInfo.version` 为 `0035`（`tools/mcp_protocol.c` 的 `SERVER_INFO`）。

Linux 的两个 ubuntu-22.04 任务在 `.github/workflows/build.yml` 里打开 `YAN_BUILD_SEMANTIC`，安装 curl、yyjson 和 `mcp==2.3.0`，并在测试前检查 `mcp_note`、`mcp_note_tool`、`mcp_stdio`、`mcp_sdk` 的注册数为 4。windows-2022 仍只做 Debug，配置步骤不打开 `YAN_BUILD_SEMANTIC`，也不安装 RISC-V 工具链。

规格 R8 要求放在 `tests/` 的示例学习笔记夹具，2921fed 的树里还没有。各阶段验证明细仍只写在对应规格的 VERIFY 执行记录。



## 当前阶段

[0036](specs/0036-yanfs-multi-block-directory.md) 已批准（2026-10-20），进行中。PR1（R1+R2，[PR #62](https://github.com/YanBo-maker/YanOS/pull/62)）：`yan_mkfs` 新增 `--files N`（N=64·D−1，D=1..64；N=63 写 v1，N>63 写 version 2 多块目录，D>1 时 `--blocks` 必须大于 D），YanFS 核心能挂载并读写 v1 和 v2。PR2a（[PR #70](https://github.com/YanBo-maker/YanOS/pull/70)）：终端 Guest 改为 probe + arena + `yan_fs_init_directory` 启动；`yan_run` 缺省 RAM 改为 64 MiB，ring 基址 0x83FFC000。PR2b：`--files` 缺省改为 1023；终端与 `note_write`、`semantic_posix` 按镜像的 D/N 从 arena 或 calloc 分配服务表，v1 和任意 N 的 v2 都可挂载，临时 `ERROR CAPACITY` 守卫已删除；语义检索和 MCP 检索工具（经 `host/semantic_corpus.c`）仍只接受 slot < 63 的文件，遇到 slot ≥ 63 的文件返回 CORRUPT，完整支持 v2 要等 0036-R6（PR4）；R3-AC1 的 arena 实测和 R3-AC2 的 32 MiB 预算由 CI 测试覆盖。`yan_run` 的「加载段多于 16 个」拒绝只对导出 arena 符号的 ELF 生效；两个符号都不导出的 ELF 不做该检查，照常运行。R5-AC1 的 5×10⁷ 步数上限保留在 0036（#70 裁定），由 PR2b 之后的 PR3（0036-R8）达标；PR #70 记录的 N=1023 实测步数是 R8 的改动前基线。

0036-R8 的排序、名称索引和传输优化已在本分支实现，新增小文件读取复用；默认回归、sanitizer、Windows、性能及实际变异验证已完成，独立文档对齐和总审核已完成，未合入 main。命令、出处和磁盘格式保持；名称索引工作区的别名拒绝规则已于 2026-10-21 获项目所有者批准。完整 v2 Host 检索仍由 R6（PR4）交付，迁移工具由 R7（PR5）交付。

[0035](specs/0035-agent-writable-knowledge.md) 的规格头仍是 Approved（2026-10-20）。Host 侧镜像旁锁与原子写已随 [PR #52](https://github.com/YanBo-maker/YanOS/pull/52) 合入 main（4af3cfd）。`yanos_note_create`、`yanos_note_replace` 与 `--allow-write` 已随 [PR #55](https://github.com/YanBo-maker/YanOS/pull/55) 合入 main（2921fed）。`serverInfo.version` 为 `0035`（`tools/mcp_protocol.c` 的 `SERVER_INFO`）。

Linux 的两个 ubuntu-22.04 任务在 `.github/workflows/build.yml` 里打开 `YAN_BUILD_SEMANTIC`，安装 curl、yyjson 和 `mcp==2.3.0`，并在测试前检查 `mcp_note`、`mcp_note_tool`、`mcp_stdio`、`mcp_sdk` 的注册数为 4。windows-2022 仍只做 Debug，配置步骤不打开 `YAN_BUILD_SEMANTIC`，也不安装 RISC-V 工具链。

规格 0035-R8 要求放在 `tests/` 的示例学习笔记夹具，2921fed 的树里还没有。各阶段验证明细仍只写在对应规格的 VERIFY 执行记录。



## 2026-10-22：dsh 真实双库试用前的当前阶段

当前补齐 [0035](specs/0035-agent-writable-knowledge.md) R8 的学习笔记示例与 Host／Guest 联合验收。新建、整文件覆盖、预览和双镜像实例已具备；本阶段把普通笔记中的原文依据、独立学习记录、确认后提交以及重启读回串成可复现流程。五个学习块沿用已批准的约定，测试中的确认与理解状态都是模拟示例，不代表项目所有者已经学会。

R8 的示例与联合验收已实现，本机回归和实际变异检查已完成。独立 dsh 已完成代码核对并提出文档对齐意见，正式文档已按意见修订；验证范围、修订复核和总审核记录见该规格的 VERIFY 执行记录。测试提交 `f93bcfd` 与文档提交 `0aee7d2` 已发布为 [PR #85](https://github.com/YanBo-maker/YanOS/pull/85)，base 为 main；当前精确 head 的远端检查及实际任务日志见该 PR，尚未合入。0035 仍为 Approved，不以 R8 补齐宣称整份规格已交付。

[0036](specs/0036-yanfs-multi-block-directory.md) 的 R1–R3 与 R8 已随 [PR #80](https://github.com/YanBo-maker/YanOS/pull/80) 等合入 main（`abbb151`）。R4/R6 的 [PR #81](https://github.com/YanBo-maker/YanOS/pull/81) 和 R7 离线迁移的 [PR #82](https://github.com/YanBo-maker/YanOS/pull/82) 已发布，仍待合入；本阶段从 main 独立开发，不包含这两项待合入的实现。



## 2026-10-22：dsh 真实双库试用阶段


当前按 [0035](specs/0035-agent-writable-knowledge.md) R8–R11 验证 dsh 的真实双库使用：从普通库检索并读取原文，向学习库预览记录，经闫博确认后提交，再重启 MCP 和通过生产 Guest 终端读回。学习记录保留空的 `known`；保存确认不代表确认学会。

检索、原文读取、预览和确认后的保存均已实测，重启与 Guest 读回和普通库隔离已由总审核核对。初次消费者在预览前异常退出，同一会话唯一一次重试成功；原因未确定，不能据此宣称客户端稳定性已经充分验证。接入说明与执行边界已由原独立只读 dsh 会话核对，总审核已完成本地收口；本轮文档已获准发布为 [PR #86](https://github.com/YanBo-maker/YanOS/pull/86)，暂以 PR #85 分支为 base。最新提交的远端检查与原始日志见该 PR，合入状态单独跟踪。

前一阶段学习笔记联合验收已发布为 [PR #85](https://github.com/YanBo-maker/YanOS/pull/85)，精确 head `30916a6` 的远端检查及原始日志已核对通过，尚未合入；0035 整体仍为 Approved。本分支基于该 head，不包含仍待合入的 [0036](specs/0036-yanfs-multi-block-directory.md) R4/R6（[PR #81](https://github.com/YanBo-maker/YanOS/pull/81)）和 R7（[PR #82](https://github.com/YanBo-maker/YanOS/pull/82)）。执行记录见 0035 的 VERIFY，操作入口见 [dsh 双库接入](dsh-mcp-quickstart.md)。



## 2026-10-21：进入 0036-R4/R6 前的当前阶段

[0036](specs/0036-yanfs-multi-block-directory.md) 已批准（2026-10-20），进行中。PR1（R1+R2，[PR #62](https://github.com/YanBo-maker/YanOS/pull/62)）：`yan_mkfs` 新增 `--files N`（N=64·D−1，D=1..64；N=63 写 v1，N>63 写 version 2 多块目录，D>1 时 `--blocks` 必须大于 D），YanFS 核心能挂载并读写 v1 和 v2。PR2a（[PR #70](https://github.com/YanBo-maker/YanOS/pull/70)）：终端 Guest 改为 probe + arena + `yan_fs_init_directory` 启动；`yan_run` 缺省 RAM 改为 64 MiB，ring 基址 0x83FFC000。PR2b：`--files` 缺省改为 1023；终端与 `note_write`、`semantic_posix` 按镜像的 D/N 从 arena 或 calloc 分配服务表，v1 和任意 N 的 v2 都可挂载，临时 `ERROR CAPACITY` 守卫已删除；语义检索和 MCP 检索工具（经 `host/semantic_corpus.c`）仍只接受 slot < 63 的文件，遇到 slot ≥ 63 的文件返回 CORRUPT，完整支持 v2 要等 0036-R6（PR4）；R3-AC1 的 arena 实测和 R3-AC2 的 32 MiB 预算由 CI 测试覆盖。`yan_run` 的「加载段多于 16 个」拒绝只对导出 arena 符号的 ELF 生效；两个符号都不导出的 ELF 不做该检查，照常运行。R5-AC1 的 5×10⁷ 步数上限保留在 0036（#70 裁定），由 PR2b 之后的 PR3（0036-R8）达标；PR #70 记录的 N=1023 实测步数是 R8 的改动前基线。

0036-R8 的排序、名称索引和传输优化已在本分支实现，新增小文件读取复用；默认回归、sanitizer、Windows、性能及实际变异验证已完成，独立文档对齐和总审核已完成，未合入 main。命令、出处和磁盘格式保持；名称索引工作区的别名拒绝规则已于 2026-10-21 获项目所有者批准。完整 v2 Host 检索仍由 R6（PR4）交付，迁移工具由 R7（PR5）交付。

[0035](specs/0035-agent-writable-knowledge.md) 的规格头仍是 Approved（2026-10-20）。Host 侧镜像旁锁与原子写已随 [PR #52](https://github.com/YanBo-maker/YanOS/pull/52) 合入 main（4af3cfd）。`yanos_note_create`、`yanos_note_replace` 与 `--allow-write` 已随 [PR #55](https://github.com/YanBo-maker/YanOS/pull/55) 合入 main（2921fed）。`serverInfo.version` 为 `0035`（`tools/mcp_protocol.c` 的 `SERVER_INFO`）。

Linux 的两个 ubuntu-22.04 任务在 `.github/workflows/build.yml` 里打开 `YAN_BUILD_SEMANTIC`，安装 curl、yyjson 和 `mcp==2.3.0`，并在测试前检查 `mcp_note`、`mcp_note_tool`、`mcp_stdio`、`mcp_sdk` 的注册数为 4。windows-2022 仍只做 Debug，配置步骤不打开 `YAN_BUILD_SEMANTIC`，也不安装 RISC-V 工具链。

规格 0035-R8 要求放在 `tests/` 的示例学习笔记夹具，2921fed 的树里还没有。各阶段验证明细仍只写在对应规格的 VERIFY 执行记录。


## 当前阶段

本阶段为 [Issue #61](https://github.com/YanBo-maker/YanOS/issues/61)：为 [0035](specs/0035-agent-writable-knowledge.md) 写工具参考增加自动核对，比较实际 MCP 工具列表与文档的参数、返回结构、注解和说明文字。新检查放在独立测试模块，既有测试只负责调用；生产工具、磁盘格式及 MCP 参数保持。

学习记录联合验收 [PR #85](https://github.com/YanBo-maker/YanOS/pull/85) 与 dsh 真实双库试用 [PR #86](https://github.com/YanBo-maker/YanOS/pull/86) 已于 2026-10-22 按 merge commit 合入 main（`3377a50`、`fae32e8`），阶段历史保留。两项精确 head 的远端检查与原始日志均已核对。0035 整体仍为 Approved，实际检索、确认保存与读回的范围见 VERIFY，使用入口见 [dsh 双库接入](dsh-mcp-quickstart.md)。

本轮实现、验证与独立审核已完成，对应 [PR #87](https://github.com/YanBo-maker/YanOS/pull/87) 已改以 main 为 base；原独立只读 dsh 与总审核负责对齐。本阶段的检查、原始日志与合入状态以该 PR 的实时记录为准。验证和审核状态记录在 0035 VERIFY。[0036](specs/0036-yanfs-multi-block-directory.md) R4/R6（[PR #81](https://github.com/YanBo-maker/YanOS/pull/81)）及 R7（[PR #82](https://github.com/YanBo-maker/YanOS/pull/82)）仍待合入，本分支不含这些阶段。




## 2026-10-21 R4/R6 本机审核完成时的当前阶段（原文追加）

[0036](specs/0036-yanfs-multi-block-directory.md) 进行中。多块目录、按容量分配服务表及默认 1023 文件镜像已随 [PR #62](https://github.com/YanBo-maker/YanOS/pull/62)、[PR #70](https://github.com/YanBo-maker/YanOS/pull/70)、[PR #76](https://github.com/YanBo-maker/YanOS/pull/76) 合入 main。R8 的排序、名称索引、传输与小文件读取优化已随 [PR #80](https://github.com/YanBo-maker/YanOS/pull/80) 合入（`abbb151`）；命令、出处和磁盘格式保持。

当前推进已批准的 R4＋R6，基线为 `abbb151`。本分支已将 Host 语义语料和 MCP 检索改为按镜像容量工作，普通 backlinks 改为前 20 项及完整 total；完整回归、实际变异和固定真实模型高槽位验证已通过，独立对齐与总审核已完成，尚未合入 main。终端、Host CLI 和 MCP 的大容量验收按 R4/R6 执行；R7 离线迁移留在后续阶段。0036 整体仍为 Approved。

[0035](specs/0035-agent-writable-knowledge.md) 的规格头仍是 Approved（2026-10-20）。Host 侧镜像旁锁与原子写已随 [PR #52](https://github.com/YanBo-maker/YanOS/pull/52) 合入 main（4af3cfd）。`yanos_note_create`、`yanos_note_replace` 与 `--allow-write` 已随 [PR #55](https://github.com/YanBo-maker/YanOS/pull/55) 合入 main（2921fed）。`serverInfo.version` 为 `0035`（`tools/mcp_protocol.c` 的 `SERVER_INFO`）。

Linux 的两个 ubuntu-22.04 任务在 `.github/workflows/build.yml` 里打开 `YAN_BUILD_SEMANTIC`，安装 curl、yyjson 和 `mcp==2.3.0`，并在测试前检查 `mcp_note`、`mcp_note_tool`、`mcp_stdio`、`mcp_sdk` 的注册数为 4。windows-2022 仍只做 Debug，配置步骤不打开 `YAN_BUILD_SEMANTIC`，也不安装 RISC-V 工具链。

规格 0035-R8 要求放在 `tests/` 的示例学习笔记夹具，2921fed 的树里还没有。各阶段验证明细仍只写在对应规格的 VERIFY 执行记录。



## 当前阶段

当前整合 [0036](specs/0036-yanfs-multi-block-directory.md) R4/R6 大容量检索：将 [PR #81](https://github.com/YanBo-maker/YanOS/pull/81) 的已实现能力与 main `0948b94` 合并，核对终端、Host 与 MCP 按镜像实际容量工作。文件名、磁盘格式、出处身份、原有 MCP 参数和语义分段上限保持。

主线已具备 [0035](specs/0035-agent-writable-knowledge.md) 学习记录联合验收、dsh 双库真实试用和写工具文档自动核对；[PR #85](https://github.com/YanBo-maker/YanOS/pull/85)、[PR #86](https://github.com/YanBo-maker/YanOS/pull/86)、[PR #87](https://github.com/YanBo-maker/YanOS/pull/87) 已合入，其精确提交的检查与原始日志已核对。接入入口见 [dsh 双库接入](dsh-mcp-quickstart.md)。

本轮本地整合回归与独立对齐已完成，具体范围见 0036 VERIFY；本次整合的发布、远端检查和合入状态统一以 PR #81 的实际记录为准，不把旧 head 的 CI 作为新树的通过证据。R7 离线迁移仍在后续 [PR #82](https://github.com/YanBo-maker/YanOS/pull/82)；0035、0036 整体状态仍为 Approved。



## 当前阶段

当前整合 [0036](specs/0036-yanfs-multi-block-directory.md) R7 离线迁移：将 [PR #82](https://github.com/YanBo-maker/YanOS/pull/82) 的原实现与已验证的父分支 `f10516e` 合并，核对迁移、附件清理、来源身份与当前检索、学习记录功能共同工作。旧镜像只读，目录槽号、名称和内容保持，盘上语义索引复用，内存词项索引重建后比较结果。

主线已具备 [0035](specs/0035-agent-writable-knowledge.md) 学习记录联合验收、dsh 双库真实试用和写工具文档自动核对，接入见 [dsh 双库接入](dsh-mcp-quickstart.md)。大容量检索已完成整合并发布为 [PR #81](https://github.com/YanBo-maker/YanOS/pull/81)，精确 head 的远端检查已通过，尚未合入 main。

本地整合与验证已完成，补齐迁移旁锁保留和索引不改写断言，并修复测试夹具的 PID 发布与子进程就绪竞态；生产接口保持。独立对齐和总审状态见 0036 VERIFY。本轮更新尚未发布，不沿用旧 head 的 CI 结论；发布、远端检查和合入状态统一以 PR #82 为准。0035、0036 整体保持 Approved。



## 当前阶段

[0036](specs/0036-yanfs-multi-block-directory.md) R4/R6 大容量检索与 R7 离线迁移已合入 main：[PR #81](https://github.com/YanBo-maker/YanOS/pull/81) 的 merge commit 为 `79c8e44`，[PR #82](https://github.com/YanBo-maker/YanOS/pull/82) 为 `26c25fc`，保留已发布阶段历史。`26c25fc` 的文件树与已审核的 `1150c9a` 相同，该 main 提交的三项 CI 均已通过；验证明细见 0036 VERIFY。

主线包含 [0035](specs/0035-agent-writable-knowledge.md) 学习记录联合验收、dsh 双库真实试用和写工具文档自动核对，接入见 [dsh 双库接入](dsh-mcp-quickstart.md)。本轮总审核根据 dsh 全面文档核查修正合入状态、接口说明及证据入口，生产代码和测试输入保持。

0034 按自身 AC9.6 更新为 Implemented；0035、0036 整体保持 Approved。R8 跨版本对比的仓库内重跑入口与 4095 档性能验收分别跟踪于 [#89](https://github.com/YanBo-maker/YanOS/issues/89)、[#90](https://github.com/YanBo-maker/YanOS/issues/90)，不以容量支持代替性能验收。



## 当前阶段

当前补齐 [0036](specs/0036-yanfs-multi-block-directory.md) R8 历史行为对比的仓库内重跑入口，跟踪于 [#89](https://github.com/YanBo-maker/YanOS/issues/89)。入口从固定的 R8 前基线与 R8 候选重新构建，以同一组生成镜像比较终端、MCP 和镜像字节；本地分支已完成实现与本机验证，审核状态与收口结论见本轮交付材料；本阶段尚未发布。

[PR #91](https://github.com/YanBo-maker/YanOS/pull/91) 文档核查已按所有者授权合入 main，merge commit 为 `9d8cf9b`，该提交的 CI 已核对通过。主线已具备大容量检索、离线迁移、学习记录联合验收和 dsh 双库试用，接入见 [dsh 双库接入](dsh-mcp-quickstart.md)。本轮验证明细与历史对比边界见 [0036 VERIFY](specs/0036-yanfs-multi-block-directory.md#verify-执行记录)。

0035、0036 整体保持 Approved；4095 档性能验收继续跟踪于 [#90](https://github.com/YanBo-maker/YanOS/issues/90)。本轮新增入口的发布、远端 CI 和合入状态随关联 PR 记录。



## 当前阶段

[PR #92](https://github.com/YanBo-maker/YanOS/pull/92)已按所有者授权合入main（d28c729），保留历史；完整历史比较仍由操作员显式运行。

当前[Issue #90](https://github.com/YanBo-maker/YanOS/issues/90)的[0040实现](specs/0040-4095-file-performance.md)已完成本机验收：固定4095满库夹具的九项操作均达到所有者要求，原1023/2047门槛保留。实现与验证状态见[0040 VERIFY](specs/0040-4095-file-performance.md#verify-执行记录)。独立代码与文档审核及总审已通过，已获所有者批准发布至[PR #93](https://github.com/YanBo-maker/YanOS/pull/93)；最新CI结果与原始工件见该PR，本阶段尚未合入main。

0035、0036及0040整体保持Approved。主线已有大容量检索、离线迁移、学习记录联合验收和dsh双库试用，接入见[dsh双库接入](dsh-mcp-quickstart.md)。



### 2026-10-27：PR #94 合入前当前阶段快照

## 当前阶段

[0040](specs/0040-4095-file-performance.md)的4095文件性能验收已获所有者认可，并通过[PR #93](https://github.com/YanBo-maker/YanOS/pull/93)合入main（`552dcde`），保留阶段提交。合并代码树与已审核且三项CI通过的PR树一致；精确main提交的[独立CI](https://github.com/YanBo-maker/YanOS/actions/runs/40361835398)也已完成，三项结果及原始日志均核对通过。验证范围与原始工件见[0040 VERIFY](specs/0040-4095-file-performance.md#verify-执行记录)。

当前处理[Issue #83](https://github.com/YanBo-maker/YanOS/issues/83)：补齐离线迁移附件末尾探测的EINTR处理。dsh负责编码和独立只读审核，总审核负责整合验证及正式文档；本地实现、完整验证、独立dsh复核及总审核已完成，所有者已批准推送、创建PR并运行CI；发布与远端检查见该Issue关联PR。原错误分类、清理行为、只读来源和磁盘格式保持。

0035、0036整体保持Approved，0040为Implemented。主线已有大容量检索、离线迁移、学习记录联合验收和dsh双库试用，接入见[dsh双库接入](dsh-mcp-quickstart.md)。



### 2026-10-27：PR #95 合入前当前阶段快照

## 当前阶段

[0040](specs/0040-4095-file-performance.md)的4095文件性能验收已获所有者认可，经[PR #93](https://github.com/YanBo-maker/YanOS/pull/93)合入main（`552dcde`）；精确main的三项CI和原始日志已核对通过，验收边界见该规格VERIFY。

当前处理[Issue #88](https://github.com/YanBo-maker/YanOS/issues/88)：为镜像符号链接入口补齐附件定位验收，核对真实附件、入口旁诱饵、来源身份和旁锁位置。dsh编码、本机完整回归、实际变异、独立dsh正式审核与总审核已完成；所有者已批准推送、创建PR并运行CI；发布与最新检查见该Issue关联PR。沿用0036-R7已批准行为，生产实现与接口保持。

附件末尾探测的EINTR修复单独位于[PR #94](https://github.com/YanBo-maker/YanOS/pull/94)，三项CI已核对通过，仍待合入；本轮直接基于main开发。0035、0036整体保持Approved，0040为Implemented。双库接入见[dsh试用说明](dsh-mcp-quickstart.md)。



### 2026-10-27：Issue #84 前的当前阶段

## 当前阶段

0036-R7迁移可靠性收口：附件末尾EOF探测的EINTR修复已随[PR #94](https://github.com/YanBo-maker/YanOS/pull/94)以merge commit `203825a`合入main，保留原阶段提交；镜像符号链接入口的附件定位验收见[PR #95](https://github.com/YanBo-maker/YanOS/pull/95)。所有者已明确批准两项合入；整合核验、最新合入提交与CI入口随PR #95维护。既有接口、磁盘格式、来源身份、旁锁和失败清理契约保持，详见[0036 VERIFY](specs/0036-yanfs-multi-block-directory.md#verify-执行记录)。

[0040](specs/0040-4095-file-performance.md)的4095文件性能验收已获所有者认可，已随[PR #93](https://github.com/YanBo-maker/YanOS/pull/93)合入main（`552dcde`）。0035、0036整体保持Approved，0040为Implemented；各阶段验证范围分别记录，不将一次PR结果当作另一整合树的验证。现有dsh双库接入见[试用说明](dsh-mcp-quickstart.md)。



### 2026-10-28：整合PR #96并继续0036-R3

## 当前阶段

当前处理[Issue #84](https://github.com/YanBo-maker/YanOS/issues/84)：核对离线迁移故障测试的实际符号覆盖。新增独立Linux检查模块，比较链接声明、故障包装定义与正常CLI导入；dsh已完成编码和定向验证，完整Release回归、独立只读dsh复核与总审核已通过；所有者已批准推送、创建PR并运行CI；发布与最新检查见该Issue关联PR。当前生产代码、磁盘格式、MCP接口、故障注入逻辑和独立数据oracle保持。

[PR #94](https://github.com/YanBo-maker/YanOS/pull/94)与[PR #95](https://github.com/YanBo-maker/YanOS/pull/95)均已按所有者授权合入main，最新合并为`4021361`，原阶段历史保留；整合CI及原始工件已核对通过，主线运行另见PR记录。0035、0036整体保持Approved，0040为Implemented。双库接入见[dsh试用说明](dsh-mcp-quickstart.md)。



## 2026-10-29 开始Issue #63前的当前阶段

0036-R3内存验收补强（[Issue #79](https://github.com/YanBo-maker/YanOS/issues/79)、[Issue #78](https://github.com/YanBo-maker/YanOS/issues/78)）：已实现执行侧分配观测，坏头检查不再依赖最后才填写的Guest统计字段；预算测试独立运行生产终端，采用实测用量。R1发现的本地输入检查和历史对比清单两项问题已修复，修后本机验证完成；同一独立只读dsh复核通过，已发布为[PR #97](https://github.com/YanBo-maker/YanOS/pull/97)。所有者已认可本轮验收结果并授权以merge commit合入；实际合入与最新CI状态见该PR。行为与成功标准沿用[0036-R3](specs/0036-yanfs-multi-block-directory.md#0036-r3内存按实际容量分配)，生产代码、公开接口和磁盘格式保持。

本阶段从main `4021361`独立开发，现已整合获所有者批准合入的[PR #96](https://github.com/YanBo-maker/YanOS/pull/96)（main `9534a9a`）；原R3本地证据与新整合验证分别记录；新整合本机验证和独立核对完成；各提交的远端验证分别记录在[PR #97](https://github.com/YanBo-maker/YanOS/pull/97)。0036整体状态仍为Approved；本轮意图已获所有者认可，学习理解程度仍由项目所有者判断。



0036-R1格式化参数校验整理（[Issue #63](https://github.com/YanBo-maker/YanOS/issues/63)）：`yan_mkfs` 将显式 `--files` 的范围、目录几何校验和目录块数计算归并为一次解析；默认容量仍为1023文件、16块目录。已完成实现、本机验证、独立只读dsh核对与总审；发布与远端CI状态以交付材料及对应PR为准。本轮从main `2fb0be6`开发，沿用[0036-R1](specs/0036-yanfs-multi-block-directory.md#0036-r1mkfs-设定文件数)和0021格式化契约，接受的输入、诊断、退出码、镜像字节和失败边界保持。

0036整体仍为Approved。实现、验证与所有者审查分别记录；本轮合入与远端验证状态以交付材料及对应PR为准；学习理解程度由项目所有者判断。


主线文档与实现对齐修正：更新 README 入口、镜像旁锁的平台限制及 CI 覆盖说明，为旧决策和性能规划补充固定快照引用与后续结论。历史原文保留，程序行为和规格状态保持。

上一开发阶段的0036-R1格式化参数校验整理已于2026-10-29经[PR #98](https://github.com/YanBo-maker/YanOS/pull/98)合入 main（`55069e9`），实现、独立核对与所有者意图验收已完成；该PR的三项远端CI通过，验证范围见[0036 VERIFY](specs/0036-yanfs-multi-block-directory.md#r1-issue-63格式化参数校验归并2026-10-29)。0035、0036整体仍为Approved，0040为Implemented；学习理解程度由项目所有者判断。

### 2026-10-30：PR #109 合入前的当前阶段

## 当前阶段

用法入口与平台覆盖说明收尾：在 `yan_run --disk-image` 示例旁说明Linux/WSL旁锁、锁冲突退出码及Windows限制；明确Windows的文档判据自测与Linux的MCP服务验收范围。程序行为、工具参数和CI配置保持。

前一组六项文档修正已随[PR #100](https://github.com/YanBo-maker/YanOS/pull/100)以`2233ea8`合入main；其合入前验证已核对，合入后的[主线CI](https://github.com/YanBo-maker/YanOS/actions/runs/40892892526)已由Actions API确认通过。本阶段不新增Windows原生MCP支持，0035、0036整体仍为Approved，0040为Implemented；学习理解程度由项目所有者判断。


### 2026-10-31：PR #113/#114 合入前的当前阶段

## 当前阶段

0041 笔记元数据的 MCP 只读工具：新增只读工具 `yanos_note_meta`，由独立开关 `--allow-meta` 门控，与 `--allow-write` 正交，补齐 [0027](specs/0027-note-metadata.md) 元数据观察缺失的 MCP 用户面。工具返回 title/created/modified/tag/link（含 link 的 OK/MISSING）与 `has_header`，不返回正文、不读目标正文判定链接健康、不预检正文，因此无头旧文件与二进制正文照常观察，头部损坏报 METADATA。默认启动态仍与 0033 六工具逐字节相同，`serverInfo.version` 保持 `0035`。已随[PR #109](https://github.com/YanBo-maker/YanOS/pull/109)以 merge commit `b994150` 合入 main。


## 2026-11-02：0042开始前的当前阶段快照

0041 笔记元数据的 MCP 只读面：新增两个只读工具，同由独立开关 `--allow-meta` 门控、与 `--allow-write` 正交，补齐 [0027](specs/0027-note-metadata.md) 缺失的 MCP 用户面。`yanos_note_meta` 返回单文件 title/created/modified/tag/link（含 OK/MISSING）与 `has_header`，只校验目标头、不预检正文，无头旧文件与二进制正文照常观察；`yanos_note_list` 提供全库名单与 tag AND 筛选，沿 0027:83 全库预检，任一坏头即 METADATA 且不出半份名单。默认态仍与 0033 六工具逐字节相同，`serverInfo.version` 保持 `0035`。已分别随[PR #109](https://github.com/YanBo-maker/YanOS/pull/109)（`b994150`）与[PR #113](https://github.com/YanBo-maker/YanOS/pull/113)合入 main。

上一阶段「用法入口与平台覆盖说明收尾」已随[PR #100](https://github.com/YanBo-maker/YanOS/pull/100)以`2233ea8`合入main；其合入前验证已核对，合入后的[主线CI](https://github.com/YanBo-maker/YanOS/actions/runs/40892892526)已由Actions API确认通过。0035、0036、0041整体仍为Approved，0040为Implemented；学习理解程度由项目所有者判断。

<!-- 0042阶段切换：以上为上一当前阶段的原文快照。 -->


## 2026-11-02：0042规格锁定时的当前阶段快照

0042 持续文档结构检查：按[0006决策](decisions/0006-continuous-doc-invariants.md)把 STATUS 字节上限及规格索引行数接入默认测试，规则见[0042](specs/0042-continuous-doc-invariants.md)。已有候选实现与定向验证，当前规格为 Approved；独立审核与本阶段交付仍在进行。只做两项结构测量，链接、状态和逐文件对应仍由文档审核判断，前端保持预留。

<!-- 0042本地实现：以上保留规格锁定时的当前段落。 -->


## Issue #179 开始前的当前阶段（2026-11-02）

0042 持续文档结构检查已本地实现：Python可用时，默认测试检查 STATUS 字节预算和规格索引行数，保持合法0002占位与多字节边界行为。[0042](specs/0042-continuous-doc-invariants.md)定义范围、错误与验收；本机定向验证及独立对齐的原始记录随阶段PR提供，完整远端CI与合入记录由该PR绑定的精确提交承载。本检查不解析链接、状态或逐文件对应，不代替语义审核，前端保持预留。

<!-- 上段当前阶段原样保留。 -->


## 0043开始前的当前阶段（2026-11-02）

Issue #179 的分层检查范围说明已本地完成：[检查器](../tests/layering_gate.py)保留单行字面 include 与区分大小写的 `tests/` 路径匹配，README同步说明续行、大小写变体、宏与间接依赖的检测限制；不改变单向依赖规范或检查逻辑。验收与发布状态由阶段PR承载，前端保持预留。

<!-- 上段原文保留。 -->


## 0043本机候选完成前的当前阶段（2026-11-02）

0043 性能验收归并已锁定规格，尚未实现：统一首轮矩阵与4095独立复轮，同时保留真实大容量建盘和原预算。[0043](specs/0043-performance-validation-dedup.md)定义新复轮选项、完整判定与证据；当前实现与远端结果不能提前视作通过。前阶段分层范围说明见[PR #188](https://github.com/YanBo-maker/YanOS/pull/188)，前端保持预留。

<!-- 上段原文保留。 -->

## 2026-11-02：0043 本机候选完成快照

0043 性能验收归并的本机候选已完成并通过定向验证：合并首轮矩阵与4095独立复轮，保留真实大容量建盘、原预算和完整证据；[0043](specs/0043-performance-validation-dedup.md)记录当前范围，独立审核和远端交付仍待完成。前阶段范围说明已随[PR #188](https://github.com/YanBo-maker/YanOS/pull/188)合入，前端保持预留。


## 2026-11-02：0043 独立复核前快照

0043 性能验收归并已完成本机实现与定向验证：统一首轮矩阵和4095独立复轮，保留生产建盘、原预算与完整证据。独立审核发现的文档遗漏正在修正，待同一会话复核；远端交付以本阶段PR为准。[规格与验收](specs/0043-performance-validation-dedup.md)。前阶段[PR #188](https://github.com/YanBo-maker/YanOS/pull/188)已合入，前端保持预留。

## 2026-11-02：0043 合入前交付快照

0043 性能验收归并已完成本机实现与定向验证：统一首轮矩阵和4095独立复轮，保留生产建盘、原预算与完整证据。总审核已补齐独立审核指出的文档遗漏；复核结论与远端交付以本阶段PR为准。[规格与验收](specs/0043-performance-validation-dedup.md)。前阶段[PR #188](https://github.com/YanBo-maker/YanOS/pull/188)已合入，前端保持预留。

## 0043 当前阶段归档（2026-11-02，开始0044）

0043 性能验收归并已随[PR #189](https://github.com/YanBo-maker/YanOS/pull/189)合入main（`148c71f`）：默认统一首轮矩阵与4095独立复轮，生产建盘、原预算和完整证据保持。独立dsh、总审核及精确提交远端验收已完成；明细见[0043 VERIFY](specs/0043-performance-validation-dedup.md#verify-执行记录)与阶段PR。前端保持预留。

## 0044 实施状态归档（2026-11-03，审核修补）

0044概念与命题图进入实施：以显式概念、类型化关系和具名块原文描述已记录知识范围，先实现独立Host C服务及Agent可调用的JSON命令入口。规格见[0044](specs/0044-evidence-knowledge-graph.md)，方向见[决策0008](decisions/0008-evidence-knowledge-graph.md)。dsh负责编码，独立源码与文档审核、总审及本地验收尚待完成；未发布、未运行本阶段远端CI。前端和新增MCP工具不在本阶段范围。

## 0044 本地验收状态归档（2026-11-03，主线交付）

0044概念与命题图已完成本地实现与回归：显式概念、类型化关系和具名块原文可经独立Host C接口与JSON命令读取。审核修补及验收结论见[0044 VERIFY](specs/0044-evidence-knowledge-graph.md#verify-执行记录)；未发布、未运行本阶段远端CI、未合入main。前端和新增MCP工具不在本阶段范围。

**测量caveat**：0044本机早期完整Linux、Windows与既有17组变异分别对应不同源码冻结；修后图定向证据不作全量重跑。精确发布head的远端完整结果后来补齐，明细只记0044 VERIFY，不把本地或旧阶段的测量并成一次执行。

## 0044 当前阶段归档（2026-11-03，开始0045）

0044显式知识图已随[PR #193](https://github.com/YanBo-maker/YanOS/pull/193)合入main（`ed36131`）：提供可重建的概念、别名、命题及原文出处，供Agent通过Host C接口和Linux/WSL JSON命令读取。[规格与验收](specs/0044-evidence-knowledge-graph.md#verify-执行记录)。前端与新增MCP图工具留待后续阶段。

## 2026-11-03：0045本地验收收口前

0045 MCP图工具进入验收：共享图查询服务接入可选只读工具，可按来源身份读取命题原文。[规格与验收](specs/0045-graph-mcp-tools.md#verify-执行记录)。独立审核和本阶段远端CI尚待完成，未交付主线；前端保持预留。

## 2026-11-03：0045交付前本地验收状态

0045 MCP图工具已完成本地验收、独立dsh审核与总审：可按来源身份查询显式概念和命题并读取原文。[规格与验收](specs/0045-graph-mcp-tools.md#verify-执行记录)。本阶段发布与远端CI待执行，尚未交付主线；前端保持预留。

## 2026-12-01：Issue #200 文档清理归档（从 STATUS.md 收敛移出的阶段细目与旧段落）

以下段落原位于 `docs/STATUS.md`（`main` `87811b9`）的「已交付能力」「覆盖边界」和「下一步」中；按 Issue #200 与 0034 R6 将 `STATUS.md` 收敛为每份规格一行能力摘要、移除历史阶段计数与过期快照，原样归档于此：

- 0045 MCP图工具：可选开启图列表/概念查询，来源绑定原文读取；[PR #196](https://github.com/YanBo-maker/YanOS/pull/196)、[规格](specs/0045-graph-mcp-tools.md)。
- 0044 显式知识图：跨文件概念聚合、类型化命题及完整块出处，独立只读Host接口；[PR #193](https://github.com/YanBo-maker/YanOS/pull/193)、[规格](specs/0044-evidence-knowledge-graph.md)。
- 0043 性能验收归并：默认单一实际入口，保留生产建盘、独立复轮及完整预算判据；已随[PR #189](https://github.com/YanBo-maker/YanOS/pull/189)合入main。[0043](specs/0043-performance-validation-dedup.md)
- 0035 dsh 双库真实试用已在独立样本镜像完成，经确认保存记录并由重启 MCP 与生产 Guest 读回；接入文档已完成独立对齐。[接入说明](dsh-mcp-quickstart.md)
- 0035 写工具参考自动核对已随 [PR #87](https://github.com/YanBo-maker/YanOS/pull/87) 合入 main：真实工具列表比较与纯检查器自测分别运行。[工具说明](mcp-write-tools.md)
- 0036 多块目录与容量分配（R1–R3）、查询性能优化（R8）已在 main；R4/R6 大容量终端、Host 和 MCP 检索已随 PR #81 合入 main（`79c8e44`）。[0036](specs/0036-yanfs-multi-block-directory.md)，[PR #81](https://github.com/YanBo-maker/YanOS/pull/81)
- 0036 R7 离线迁移已随 PR #82 合入 main（`26c25fc`）；可复制镜像和附件，保留槽号与库身份。[PR #82](https://github.com/YanBo-maker/YanOS/pull/82)
- 0036 R7附件EOF探测的EINTR修复已随[PR #94](https://github.com/YanBo-maker/YanOS/pull/94)合入main（`203825a`）；只重试受中断的单次读取，原错误分类与清理保持。[验证记录](specs/0036-yanfs-multi-block-directory.md#r7-issue-83附件eof探测的eintr处理2026-10-27)
- 0036 R7镜像符号链接入口的默认测试检查真实附件、诱饵隔离、来源身份与旁锁位置。[PR #95](https://github.com/YanBo-maker/YanOS/pull/95)，[测试入口](../tests/run_yanfs_migrate_symlink.py)，[验收依据](specs/0036-yanfs-multi-block-directory.md#0036-r7离线迁移库身份不变)
- 0036 R8 历史行为对比重跑入口已随[PR #92](https://github.com/YanBo-maker/YanOS/pull/92)合入main（`d28c729`）；完整历史比较由操作员运行，默认门禁核对夹具和判定器。[入口](../tests/guest/run_yanfs_r8_parity.py)，[验证记录](specs/0036-yanfs-multi-block-directory.md#verify-执行记录)
- 0040 4095性能门禁与局部优化已随[PR #93](https://github.com/YanBo-maker/YanOS/pull/93)合入main（`552dcde`），阶段历史保留。[0040](specs/0040-4095-file-performance.md)
- 0036 R3已提供执行侧内存验收与独立预算测量；发布、合入和最新检查见[PR #97](https://github.com/YanBo-maker/YanOS/pull/97)。[验收依据](specs/0036-yanfs-multi-block-directory.md#0036-r3内存按实际容量分配)
- 0036 R7提供Linux故障符号核对入口，读取实际二进制与链接选项；故障运行逻辑和数据oracle保持。[Issue #84](https://github.com/YanBo-maker/YanOS/issues/84)，[检查入口](../tests/run_yanfs_migrate_symbols.py)
- 0036 R1已归并格式化参数校验，并补充边界、前导零和错误路径的CLI验收；已随[PR #98](https://github.com/YanBo-maker/YanOS/pull/98)合入main（`55069e9`），原有使用方式保持。[验证记录](specs/0036-yanfs-multi-block-directory.md#r1-issue-63格式化参数校验归并2026-10-29)
- 0041 元数据的 MCP 只读面：`yanos_note_meta` 返回一篇笔记的 title/created/modified/tag/link 与 `has_header`，`yanos_note_list` 返回全库名单并支持 tag AND 筛选（沿 0027:83 全库预检），两者都由 `--allow-meta` 单独开启、与 `--allow-write` 正交；默认态与 0033 六工具逐字节相同。已随[PR #109](https://github.com/YanBo-maker/YanOS/pull/109)（`b994150`）与[PR #113](https://github.com/YanBo-maker/YanOS/pull/113)合入main。[0041](specs/0041-note-meta-mcp-tool.md)，[决策 0005](decisions/0005-note-meta-mcp-tool.md)
- 0042 持续文档结构检查。[0042](specs/0042-continuous-doc-invariants.md)，实现提交[`a5e6f4d`](https://github.com/YanBo-maker/YanOS/commit/a5e6f4d618ba7891834445e6dacdbc34ee8bd898)。
- Issue #179 已补充分层门禁的检测范围说明；检查逻辑保持原样，未把字面扫描提升为预处理或完整依赖证明。[说明](../tests/layering_gate.py)

覆盖边界与下一步旧快照原文：

- Linux CI（[`build.yml`](../.github/workflows/build.yml)，`abe4b93`）打开 `YAN_BUILD_SEMANTIC` 因此构建 `yan_mcp`；windows-2022 不传该开关故不构建，但**不依赖该开关的 Host 侧测试仍会注册**（实测注册总数：关 145 项、开 174 项）。注册与强制检查项、artifact 内容与保留期见该文件；工件不含生产二进制，不能据此重新哈希。
- PR #85 精确 head `30916a6` 的远端 CI 已核对通过；实际 dsh 试用单独记录在 0035 VERIFY，不算默认 CI 覆盖。
- 下一步旧文：[决策 0001](decisions/0001-roadmap-A-D-B.md) 的 A 与 D 的 CI 部分已经落在 main。B 的写工具代码已在 main（见 [0035](specs/0035-agent-writable-knowledge.md)）。C（U-mode / syscall）仍暂缓。0035 的规格状态仍是 Approved。

**测量caveat**：上文「实测注册总数：关 145 项、开 174 项」为 `abe4b93` 时点的历史快照，后续阶段（0041–0045 及门禁补充）继续注册了新测试，该历史数字不代表当前主线注册总数。

## 2026-12-25：0035/0036/0041 规格状态归口前「下一步」快照

[决策 0001](decisions/0001-roadmap-A-D-B.md)–[0009](decisions/0009-graph-agent-access.md) 中已立项的 0033–0036、0040–0045 均已合入 `main`。0035、0036、0041 的规格状态仍为 `Approved`（待项目所有者裁定是否转为 `Implemented`）。[决策 0003](decisions/0003-file-limit-and-images.md) 拆出的 0037（笔记图片）尚未入库或实现；[决策 0005](decisions/0005-note-meta-mcp-tool.md) 中 MCP 侧 `search` 的 `tag:` 操作符仍待独立立项；C（U-mode / syscall）继续暂缓，前端保持预留。

## 2026-12-25：启动 0037 阶段前替换的原「当前阶段」

0045只读MCP图工具已随[PR #196](https://github.com/YanBo-maker/YanOS/pull/196)合入main（`69c1706`）：Agent可查询显式概念和命题，并按同次来源身份读取原文。[规格与验收](specs/0045-graph-mcp-tools.md#verify-执行记录)。前端保持预留。

## 2026-12-26：0037 阶段交付前替换的原「当前阶段」

0037（笔记图片）规格已按[决策 0003](decisions/0003-file-limit-and-images.md) 与 [决策 0010](decisions/0010-0037-image-index-and-repair.md) 批准锁定，正在推进 R1/R2 纯格式与 Guest 终端 `images NAME` 实现；详见 [0037](specs/0037-note-images.md)。前端保持预留。

## 2026-12-26：启动 0046 阶段前替换的原「当前阶段」

0037 笔记图片存储、Guest 终端观察与 MCP 读写工具已随 [PR #204](https://github.com/YanBo-maker/YanOS/pull/204)（`2201f03`）、[PR #205](https://github.com/YanBo-maker/YanOS/pull/205)（`156b86f`）与 [PR #207](https://github.com/YanBo-maker/YanOS/pull/207)（`81c86bc`）合入 main：图片原字节旁置于 `<realpath(image)>.assets/img/` 并由 `img.index` 纳入整库 `source_sha256`，Guest 终端提供 `images NAME` 观察引用与断链状态，Agent 可经 `--allow-image` 只读核验读取或受控预览/原子导入（含同哈希缺失旁置补回）。[规格与验收](specs/0037-note-images.md#verify-执行记录)。前端保持预留。

## 2026-12-26：0046 阶段交付前替换的原「当前阶段」

0046（MCP 词项检索与 `tag:` 标签 AND 过滤工具）规格已按 [决策 0005](decisions/0005-note-meta-mcp-tool.md) 与 [决策 0011](decisions/0011-0046-mcp-tag-search.md) 批准锁定，正在推进只读检索服务、`--allow-term-search` 开关与 `yanos_term_search` 实现；详见 [0046](specs/0046-mcp-term-tag-search.md)。前端保持预留。

## 2026-12-26：启动 0047 阶段前替换的原「当前阶段」

0046 只读 MCP 词项检索与 `tag:` 标签 AND 过滤工具已随 [PR #210](https://github.com/YanBo-maker/YanOS/pull/210)（`48e3e83`）合入 main：Agent 可经 `--allow-term-search` 开启 `yanos_term_search`，无需向量索引或 `llama-server` 即可在 YanFS v1/v2 镜像上执行与 Guest `search [tag:TAG ...] TERMS...` 同源的同行词项与标签交集检索并核验 `source_sha256`。[规格与验收](specs/0046-mcp-term-tag-search.md#verify-执行记录)。前端保持预留。
