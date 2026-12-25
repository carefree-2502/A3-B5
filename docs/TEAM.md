# A3 和 B5 四人分工与源码导航

在 Studio 首页向下滚动到「组员分工」，切换 A3 或 B5，可以看到四个账号和对应页面。下面沿用[首页卡片](../studio/qml/OverviewPage.qml#L112-L233)的成员编号。两题中同一个编号始终对应同一个账号。

| 成员 | GitHub 账号 | A3 银行业务模拟 | B5 最佳任务分配 |
| --- | --- | --- | --- |
| 1 | [carefree-2502](#carefree-2502) | 登录、个人账号、客户录入 | 费用矩阵、输入校验、分配结果 |
| 2 | [Zarken2997](#zarken2997) | 取号、两条等候队列、叫号规则 | 搜索事件、控制接口、过程回放 |
| 3 | [1thirteen](#1thirteen) | 事件表、窗口、模拟时钟、办理过程 | 主窗口、后台求解、取消转发、性能对比 |
| 4 | [puresky271](#puresky271) | 记录、统计、业务主窗口、工作台集成 | 矩阵容器、四种搜索算法、树画布、命令行与发布 |

## 先按屏幕上的问题找人

| 屏幕上的问题 | 先找谁 | 两块代码怎样接起来 |
| --- | --- | --- |
| 客户刚录入，为什么还没有取号？ | `carefree-2502` | 录入页准备名单。到达事件由 `1thirteen` 处理，到达时才调用 `Zarken2997` 的入队方法发号。 |
| 营业厅有空窗口，为什么 005 还在等？ | `Zarken2997` | 队列决定窗口能叫哪类人。`1thirteen` 的模拟器决定窗口什么时候空闲、什么时候调用队列。 |
| 同一时刻有人办完又有人到达，先处理谁？ | `1thirteen` | 事件表先处理办结，再处理到达。这一分钟的事件全部处理完，才统一叫号。 |
| 更正一条记录后，为什么平均值变了？ | `puresky271` | 更正写入所选营业日，再读回当天记录并重算统计。原始客户名单和已经走完的模拟保持原样。 |
| 改一格费用，旧答案为什么消失？ | `carefree-2502` | 表格提交新值，控制器清除旧结果。`1thirteen` 启动下一次求解时重新取矩阵快照。 |
| 按「下一处剪枝」该看谁的代码？ | `Zarken2997` | 按钮在已记录事件中找下一次剪枝。为什么能剪、树上红框怎么画，找 `puresky271`。 |
| 为什么点了取消还要等一下？ | `1thirteen` | 界面发出请求，`Zarken2997` 定义的 `shouldCancel` 回调传递请求，`puresky271` 的搜索循环在检查点读到请求后退出。 |
| 为什么四种算法费用一样，展开节点数不同？ | `puresky271` | 搜索顺序和剪枝改变访问范围。计数定义看 `Zarken2997` 的事件说明，重复计时和方案验算看 `1thirteen` 的对比模块。 |

### 怎样打开对应代码

- **正在运行 `a3_b5_studio`**：先看 `studio/qml/` 下的按钮和数据绑定，再看 `studio/src/` 的控制器。比如[「单步」](../studio/qml/A3View.qml#L972-L982)调用 [`stepSimulation`](../studio/src/a3_controller.cpp#L636)，真正推进事件的是 [`BankSimulation::step`](../A3/simulation/bank_simulation.cpp#L176)。
- **正在运行 `a3_bank` 或 `b5_gui`**：先看 `A3/ui/` 或 `B5/ui/` 的 Qt Widgets 页面。修改独立版按钮不会改变 Studio 的按钮。两套界面复用了同一份队列、模拟器和搜索算法。
- **在本地找代码**：用 VS Code 打开仓库根目录，按 `Ctrl+P`，输入 `studio/qml/A3View.qml:973`。行号以 [`76fbe81`](https://github.com/carefree-2502/A3-B5/commit/76fbe8123887fd3ceca2d2a7a443e9d858497859) 为准。后续行号变化时，按表里的函数名或按钮文字搜索。

以下按功能划分维护和联调范围。同一文件可以有多个协作入口，例如求解器中的搜索判断、事件记录和取消检查。每个人应能说明自己负责的输入、处理、输出和验证方法。

## carefree-2502

### A3 · 从登录到客户名单

| 页面或操作 | 代码入口 | 负责的行为 |
| --- | --- | --- |
| 注册、登录、退出、个人账号 | [登录表单](../studio/qml/A3View.qml#L258-L443) · [个人账号](../studio/qml/A3View.qml#L1828-L2035) · [账号控制器](../studio/src/a3_controller.cpp#L324-L415) | 把表单交给 [`AccountStore`](../A3/account/account_store.cpp#L134) 注册、验证或修改资料。复用成员 4 提供的数据库连接。 |
| 手工录入、CSV、随机生成 | [客户录入页](../studio/qml/A3View.qml#L547-L948) · [名单管理](../studio/src/a3_controller.cpp#L416-L539) | 使用 [`Customer`](../A3/model/customer.hpp) 和 [`validateCustomer`、`importCustomersCsv`、`generateCustomers`](../A3/input/customer_input.cpp#L82)。手工成功后追加一人，导入或随机生成成功后替换名单，失败时保留原名单。 |

独立版查 [账号流程](../A3/account/account_flow.cpp)、[个人账号页](../A3/ui/account_page.cpp)、[客户录入页](../A3/ui/customer_input_page.cpp)和[页面样式](../A3/ui/member1_style.hpp)。交给模拟器的是客户名单，名单行号不作为取号编号。

**验证**：加载五人样例，手工添加一位一般客户。固定时长填 6 应拒绝，改为 5 后名单变为六人。对应 [录入测试](../A3/tests/test_member1_input.cpp)和[账号测试](../A3/tests/test_member1_account.cpp)。

### B5 · 从编辑费用到展示结果

| 页面或操作 | 代码入口 | 负责的行为 |
| --- | --- | --- |
| 编辑、导入、随机矩阵 | [矩阵与求解页](../studio/qml/B5View.qml#L167-L379) · [`setCellValue`](../studio/src/b5_controller.cpp#L293) · [`buildMatrixSnapshot`](../studio/src/b5_controller.cpp#L407) | 检查人数、任务数和费用。文件读取复用[公共解析器](../B5/input/cost_input.cpp#L138)。求解期间锁住编辑，避免界面输入和本次快照不一致。 |
| 最优格、分配清单、未分配人员 | [`isOptimalCell`](../studio/qml/B5View.qml#L18) · [结果区域](../studio/qml/B5View.qml#L388-L638) · [结果行转换](../studio/src/b5_controller.cpp#L552-L574) | 根据任务和人员下标高亮。取本次快照中的单项费用，编号从内部的 0 起算转换为界面的 1 起算。 |

独立版查 [`CostInputPage`](../B5/ui/cost_input_page.cpp#L210) 和 [`ResultPage`](../B5/ui/result_page.cpp#L98)。成员 3 负责何时启动、锁定和解锁，成员 4 负责矩阵如何存储和求解。

**验证**：加载 4×3 样例并求解，按任务顺序应显示人员 2、1、3，人员 4 空闲。把第一行第二列从 2 改成 0，原结果应清除，重算后费用从 9 降到 7。对应[页面测试](../B5/tests/test_member1_pages.cpp)。

## Zarken2997

### A3 · 从客户到达到窗口叫号

| 页面或操作 | 代码入口 | 负责的行为 |
| --- | --- | --- |
| 取号和入队 | [`WaitingQueue` 接口](../A3/model/member2_waiting_queue.hpp) · [`enqueue`](../A3/model/member2_waiting_queue.cpp#L20-L47) | 两类客户共用一个递增号码。按业务类型把新节点接到相应单链表尾部。 |
| 按窗口类型叫号 | [`callNext`](../A3/model/member2_waiting_queue.cpp#L48-L79) | 一般窗口只取一般队首。特殊窗口先取特殊队首，特殊队列为空时才取一般队首。最后一个节点出队时同时清空尾指针。 |
| 营业厅左下方的两条队列 | [队列区域](../studio/qml/A3View.qml#L1257-L1430) · [`queueRows`](../studio/src/a3_controller.cpp#L284-L305) | 从队首向后读取当前顺序，显示人数、号码和姓名。读取队列不叫号。独立版查[等候面板](../A3/ui/member2_waiting_queue_panel.cpp)。 |

**验证**：五人样例设 3 个一般窗口和 1 个特殊窗口。重置后点六次「单步」，08:10 特殊队列中有 005 赵明。再点一次到 08:16，赵明离队开始办理。对应[队列测试](../A3/tests/member2_test_waiting_queue.cpp)。

### B5 · 从搜索事件到回放

| 页面或操作 | 代码入口 | 负责的行为 |
| --- | --- | --- |
| 定义事件和控制接口 | [`SolveOptions`](../B5/solver/assignment_solver.hpp#L30-L39) · [`SearchEvent`](../B5/model/assignment_result.hpp#L27-L62) | 约定何时检查取消、是否记录、最多存多少条，以及路径、费用、下界和计数怎样表达。 |
| 记录一次搜索动作 | [`deliverEvent`](../B5/solver/assignment_solver.cpp#L37-L54) · [DFS 事件](../B5/solver/assignment_solver.cpp#L71-L102) · [A* 事件](../B5/solver/assignment_solver.cpp#L255-L277) | 在搜索产生动作时保存当时的值。事件缓存达到上限后求解继续，回放只能看到已保存的部分。 |
| 暂停、前后步、归零、下一处剪枝 | [回放页](../studio/qml/B5View.qml#L640-L1030) · [`seekNextPrune`](../studio/src/b5_controller.cpp#L620-L632) · [`updateReplayProjection`](../studio/src/b5_controller.cpp#L668) | 第 k 步对应数组下标 k−1。跳到下一处剪枝从下标 k 开始找，走到末尾再从头找。暂停只控制播放。 |

独立版查 [`SearchPanel`](../B5/ui/search_panel.cpp#L257)。节点统计和事件语义见[搜索过程设计](../B5/docs/member2_search_design.md)。控制器交给树画布的是已记录的路径和当前步号。

**验证**：用默认 DFS 分支限界求解 4×3 样例，进入搜索树，归零后点五次「下一处剪枝」。应停在第 32/36 步，当前费用 7，当前最好 9。对应[控制接口测试](../B5/tests/test_member2_solver_control.cpp)和[回放面板测试](../B5/tests/test_member2_search_panel.cpp)。

## 1thirteen

### A3 · 从模拟时钟到窗口办理

| 页面或操作 | 代码入口 | 负责的行为 |
| --- | --- | --- |
| 设置营业日、窗口数、倍速 | [模拟控制区](../studio/qml/A3View.qml#L950-L1051) · [参数设置](../studio/src/a3_controller.cpp#L142-L195) · [窗口模型](../A3/model/window.hpp) | 将窗口数量和客户名单组成一次模拟请求。倍速改变动画节奏，固定办理时长的样例结果不变。 |
| 单步、连续播放、一键完成 | [`stepSimulation`](../studio/src/a3_controller.cpp#L636) · [`onSimulationTick`](../studio/src/a3_controller.cpp#L748) · [`EventList::insert`](../A3/model/event_list.cpp#L55) | 事件链表按时间排序。手动单步前进到下一个事件时刻；连续播放时界面可以显示两个事件之间的时钟变化。 |
| 窗口叫号和办结 | [窗口状态](../studio/qml/A3View.qml#L1126-L1256) · [`BankSimulation::step`](../A3/simulation/bank_simulation.cpp#L176-L221) · [`assignIdleWindows`](../A3/simulation/bank_simulation.cpp#L263) | 先处理同一分钟的所有办结和到达，再让空闲窗口调用成员 2 的 `callNext`。办结时生成带时间的记录，交给成员 4 保存。 |

独立版查 [`BankSimulationPage`](../A3/ui/bank_simulation_page.cpp)。实时甘特图和历史甘特图共用 [`A3GanttCanvas`](../studio/src/a3_gantt_canvas.cpp#L34-L57)。模拟页读本次办理数据，记录页读已保存的数据。

**验证**：五人样例只把特殊窗口从 1 增至 2。赵明到达就能办理，结束时间从 08:24 提前至 08:18，特殊平均逗留从 14.50 降至 11.50 分钟。对应[模拟测试](../A3/tests/member3_test_simulation.cpp)和[独立页面演示](../A3/tests/member3_page_demo.cpp)。

### B5 · 从启动求解到四策略对比

| 页面或操作 | 代码入口 | 负责的行为 |
| --- | --- | --- |
| 选择策略、开始求解、取消 | [顶部操作区](../studio/qml/B5View.qml#L108-L148) · [`startSolve`、`cancelSolve`、`finishSolve`](../studio/src/b5_controller.cpp#L486-L551) | 把本次矩阵和策略交给工作线程，界面只提交取消请求。结果送回主线程后回收工作线程，按状态更新界面。 |
| 比较四种策略 | [性能页](../studio/qml/B5View.qml#L1031-L1306) · [`startBenchmark`](../studio/src/b5_controller.cpp#L731) · [对比图](../studio/src/b5_chart_canvas.cpp#L46) | 对同一输入关闭事件记录并重复计时。设置重复次数、单次超时，显示中位数、节点数和校验结果。 |
| 检查方案是否有效 | [`validateAssignment`](../B5/model/performance.cpp#L44) · [`runPerformanceComparison`](../B5/model/performance.cpp#L86) | 检查每项任务都有人、人员没有重复、费用相加正确。合法性检查不能单独证明最优，并列最优也可能对应不同人员组合。 |

独立版查 [GUI 入口](../B5/app/gui_main.cpp)、[主窗口](../B5/ui/main_window.cpp#L193)、[性能页](../B5/ui/performance_page.cpp)和 [B5 构建目标](../B5/CMakeLists.txt#L55-L85)。

**验证**：4×3 样例的四种策略都得到费用 9，按朴素 DFS、上界剪枝、动态列最小下界、A* 的顺序，展开数为 41、13、9、4。不要拿某台电脑的耗时作固定答案。对应[性能测试](../B5/tests/test_member3_performance.cpp)和[窗口联动测试](../B5/tests/test_member3_window.cpp)。

## puresky271

### A3 · 从保存结果到记录统计

| 页面或操作 | 代码入口 | 负责的行为 |
| --- | --- | --- |
| 保存和确认覆盖 | [保存按钮](../studio/qml/A3View.qml#L1052-L1070) · [`saveSimulationResult`](../studio/src/a3_controller.cpp#L833) · [`replaceRecordsForDate`](../A3/records/customer_records.cpp#L130) | 先确认所选日期是否有记录。同日替换在一个事务中完成，失败时回滚。其他营业日保留。 |
| 查号、更正、刷新统计 | [记录与统计页](../studio/qml/A3View.qml#L1485-L1826) · [`searchTicket`、`updateRecordItem`](../studio/src/a3_controller.cpp#L930-L1010) · [`computeDailyStatistics`](../A3/statistics/daily_statistics.cpp#L67) | 用营业日和取号编号定位[办理记录](../A3/model/record.hpp)。逗留时间为结束减到达，等待时间为开始减到达。按业务类型分别取平均。 |
| 连接账号、模拟和历史数据 | [数据库连接](../A3/records/database.cpp) · [独立版入口](../A3/app/main.cpp#L21) · [主窗口](../A3/ui/main_window.cpp) · [记录页](../A3/ui/records_statistics_page.cpp) | 提供数据库连接，组装各业务页。账号校验由成员 1 负责，办理记录由成员 3 的模拟器生成。 |

**验证**：用五人样例和默认 3+1 窗口，在空营业日完成模拟并保存。查 005，结束分钟从 24 更正为 20，赵明逗留从 14 分钟变为 10 分钟，特殊平均逗留从 14.50 变为 12.50 分钟。对应[统计](../A3/tests/test_member4_core.cpp)、[数据库](../A3/tests/test_records_db.cpp)和[界面集成](../A3/tests/test_records_ui.cpp)测试。

### B5 · 从矩阵存储到最优方案和树画布

| 页面或操作 | 代码入口 | 负责的行为 |
| --- | --- | --- |
| 矩阵底层、命令行 | [`CostMatrix::indexOf`](../B5/model/cost_matrix.hpp#L57) · [CLI 入口](../B5/app/main.cpp) · [交互读入](../B5/input/cost_input.cpp#L210) · [文本输出](../B5/output/assignment_output.cpp) | 人员为行，任务为列。用 `person * cols + task` 把两个下标映射到连续数组。表格编辑和高亮由成员 1 负责。 |
| 四种搜索策略 | [DFS 系列](../B5/solver/assignment_solver.cpp#L57) · [下界剪枝](../B5/solver/assignment_solver.cpp#L176-L189) · [A*](../B5/solver/assignment_solver.cpp#L227) · [下界函数](../B5/solver/assignment_solver.cpp#L416) | 一层分配一项任务，记录已用人员。DFS 回溯时还原占用，A* 优先取估价最小的候选。搜索在节点和候选处检查取消请求。 |
| 状态树布局、绘制、缩放、拖动 | [视图操作](../studio/src/b5_tree_canvas.cpp#L60-L136) · [重建树](../studio/src/b5_tree_canvas.cpp#L137) · [分配坐标](../studio/src/b5_tree_canvas.cpp#L271) · [绘制](../studio/src/b5_tree_canvas.cpp#L317) | 成员 2 决定回放到哪一步。画布把事件路径组织成树，计算节点位置，再绘制节点和连线。拖动画面不会改变搜索结果。 |

**验证**：在 4×3 样例第 32 步，前两项尝试人员 2、3，花费 6 + 1 = 7。最后一项只剩人员 1、4 可选，至少还要 6。合计至少 13，已经无法改进当前的 9。对应[求解器回归测试](../B5/tests/test_b5_assignment.cpp)。

## 公共文件怎样协作

| 共同使用的位置 | 改动时先确认什么 |
| --- | --- |
| [`A3View.qml`](../studio/qml/A3View.qml) 和 [`A3Controller`](../studio/src/a3_controller.hpp) | 同一个页面包含多个模块。按客户录入、等候队列、模拟推进、保存统计分别找成员 1、2、3、4。改甘特图时同时核对实时页和记录页。 |
| [`B5View.qml`](../studio/qml/B5View.qml) 和 [`B5Controller`](../studio/src/b5_controller.hpp) | 改矩阵和结果找成员 1，改回放找成员 2，改工作线程或对比页找成员 3。改树的绘图逻辑看成员 4 的 `B5TreeCanvas`。 |
| [求解器](../B5/solver/assignment_solver.cpp) 和 [结果类型](../B5/model/assignment_result.hpp) | 成员 4 维护搜索路径、可行性与费用，成员 2 维护事件和计数。调整事件字段时一起核对成员 3 的对比表和成员 1 的结果页。 |
| [Studio 启动](../studio/src/main.cpp)、[导航](../studio/qml/Main.qml)、[主题](../studio/qml/Theme.qml)与[构建](../studio/CMakeLists.txt) | 成员 4 统筹工作台集成。页面负责人分别检查两题的交互。改公共按钮时，两个项目都要打开验证。 |
| [A3 构建](../A3/CMakeLists.txt)、[B5 构建](../B5/CMakeLists.txt)、[持续集成](../.github/workflows/ci.yml)与[打包](../.github/workflows/release.yml) | 成员 3 维护 B5 图形程序及测试目标，成员 4 统筹 A3、Studio 和跨平台交付。跨模块验证看 [Studio 集成测试](../studio/tests/test_studio_controllers.cpp)。 |

固定输入见 [A3 五人样例](../A3/data/customers.csv)和 [B5 费用矩阵](../B5/data/assignment.txt)。业务规则和构建命令分别见 [A3 说明](../README.md)、[B5 说明](../B5/README.md)和[项目架构](ARCHITECTURE.md)。
