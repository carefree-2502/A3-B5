# A3-B5 数据结构课程综合设计（A3 银行业务模拟规格主文档）

**[四人分工与源码导航](docs/TEAM.md)** · 按 GitHub 账号或界面操作查找负责人、代码位置和验证样例。Studio 首页的「组员分工」也可以切换查看两题。

本仓库包含数据结构课程综合设计的两项核心课题与统一可视化工作台，全部核心算法、并发调度与数据存储均以 **C++17** 实现：

- **A3 银行业务模拟（`A3/`）**：已完成全部 4 板块实现与 7 组 `CTest` 回归。包含 PBKDF2-HMAC-SHA256 本地账号体系、三种客户录入、手写双单链表队列与有序离散事件链表模拟、SQLite 单事务原子保存与日结统计，以及独立 `Qt6::Widgets` 桌面端（`a3_bank`）。
- **B5 最佳任务分配方案（`B5/`）**：已完成全部核心算法、UI 与 6 组 `CTest` 回归。基于单块一维 `std::vector<int>` 行主序矩阵，实现朴素 DFS、上界剪枝、动态列最小下界分支限界与 Best-First A* 四策略求解、节点级取消/超时控制与四策略性能对比，提供纯 C++17 CLI（`b5_assignment`）与独立 `Qt6::Widgets` 桌面端（`b5_gui`）。详见 [B5/README.md](B5/README.md) 与 [B5/docs/member2_search_design.md](B5/docs/member2_search_design.md)。
- **A3-B5 Studio 统一双模块工作台（`studio/`）**：新增的 `Qt 6 Quick`（QML + 纯 C++17 控制器 + `QPainter` 矢量画布）桌面工作台（`a3_b5_studio`），非侵入式静态链接复用 `A3/` 与 `B5/` 原有核心源码，提供暖纸编辑风首页、轮播灯箱、内置 GFM Markdown 文档阅读器、A3 实时甘特图及 B5 可缩放状态空间树与性能对比图。

> **全局架构与协作索引**：项目全局系统架构图与完整技术栈请见 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)；分支流、代码风格门禁与 CI/CD 规范请见 [CONTRIBUTING.md](CONTRIBUTING.md)。本文档下文为 **A3 银行业务模拟** 的唯一权威规格与验收标准。

## 目录与文件存放

仓库顶层目录包括 `A3/`、`B5/`、`studio/`、`docs/`、`tools/` 与 `.github/`。其中 A3 的代码和样例均放在 `A3/`，下表路径以 `A3/` 为基准：

| 目录或文件 | 用途 | 负责人 |
| --- | --- | --- |
| `app/` | 启动 Qt 应用，接上登录流程和业务主窗口。 | 成员 4 |
| `data/` | 放客户 CSV 样例，已有 `customers.csv`。 | 成员 1 |
| `input/` | 手工录入、CSV 导入、随机生成和检查数据。 | 成员 1 |
| `model/` | 定义客户、队列、窗口、事件和办理记录。 | 成员 1 管客户，成员 2 管队列，成员 3 管窗口和事件，成员 4 管办理记录 |
| `simulation/` | 推进模拟时间，处理到达、叫号和办理完成。 | 成员 3 |
| `records/` | 连接 SQLite，建表，保存、查询和更正记录。 | 成员 4 |
| `statistics/` | 统计办理人数和平均逗留时间。 | 成员 4 |
| `account/` | 注册、登录、账号管理和窗口切换。 | 成员 1 |
| `ui/` | 放各页面的 `.hpp`、`.cpp` 文件。 | 各成员负责自己的页面，成员 4 组装业务主窗口 |
| `tests/` | 覆盖客户录入、手写队列、模拟引擎、统计、SQLite 事务与主窗口的 7 组自动化测试。 | 各板块负责人与成员 4 |
| `CMakeLists.txt` | 配置源码、界面文件、Qt 模块与 `CTest` 目标。 | 成员 4 |

四个板块均已落地实现并通过双平台 CI 验证，详细分工见第 4 节。

## 1. 程序怎么用

1. 注册并登录。
2. 在「客户录入」页手工录入、导入 CSV 或随机生成客户。核对姓名、到达时间和业务类型。
3. 在「银行模拟」页选营业日，设置一般窗口数和特殊窗口数，再启动模拟。默认是 3 个一般窗口和 1 个特殊窗口。每天 08:00–20:00 营业。页面显示当前时间、窗口状态和等候队列。
4. 模拟结束后保存结果。在「记录与统计」页选择营业日，按号查询或更正记录，也可以查看两类客户当天的办理人数和平均逗留时间。

### 系统账号

- **注册。** 填写用户名和两次密码。用户名必须唯一，两次密码必须一致。
- **登录和退出。** 校验用户名和密码，登录成功后打开业务主窗口。退出时清除当前账号状态，关闭业务主窗口，回到登录页。
- **个人账号。** 可以查看用户名、修改显示名称。改密前先验证原密码。

成员 1 负责整个账号流程。成员 4 提供创建业务主窗口的入口。

**数据库。** 账号和办理记录分表保存，共用 `a3_bank.db`。成员 4 用 `QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)` 获取本地数据目录，在创建目录后打开或创建数据库。在 Windows 上，该目录位于 `%LOCALAPPDATA%` 下。成员 1 复用成员 4 提供的连接。重启后仍可读取保存的数据。参考 [Qt 应用数据路径](https://doc.qt.io/qt-6/qstandardpaths.html)。

**密码。** 成员 1 用 `QPasswordDigestor::deriveKeyPbkdf2` 实现 PBKDF2-HMAC-SHA-256，迭代 600,000 次。每次注册或改密都生成新的独立随机盐。账号表保存算法、迭代次数、盐和派生值。参考 [OWASP 密码存储指南](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html)。

## 2. 客户、窗口和事件

### 客户和办理记录

每天 08:00 开门，20:00 关门，共营业 12 小时。模拟时间用开门后经过的整数分钟表示。例如 `arrival_minute = 0` 表示 08:00 到达，`arrival_minute = 6` 表示 08:06 到达。

| 信息 | 谁负责 | 什么时候填写 |
| --- | --- | --- |
| 姓名 `name` | 成员 1 | 录入、导入或随机生成时。客户可以同名。 |
| 到达时间 `arrival_minute` | 成员 1 | 录入、导入或随机生成时。 |
| 业务类型 `service_type` | 成员 1 | 录入、导入或随机生成时。`general` 是一般业务，`special` 是特殊业务。 |
| 取号编号 | 成员 2 | 客户到达时。每次模拟从 `001` 开始，两类客户共用一套号码。 |
| 开始办理时间 | 成员 3 | 窗口叫到客户时。窗口可显示号码和开始时间。 |
| 结束办理时间和办理时长 | 成员 3 | 客户办完时。模拟中按办完即离开计算。 |
| 营业日 | 成员 3 | 随本次模拟结果交付。 |

成员 4 按第 8 节的骨架提供 `model/record.hpp`，成员 3 直接引用其中的 `ServiceRecord`。还没发生的时间用 `std::optional<int>` 表示。

用 **营业日 + 取号编号** 查找一条记录，数据库为这两个字段建立联合唯一约束。每个营业日只保存一份模拟结果。同一天重新模拟后，按第 3 节的确认和事务规则替换当天记录。

### 办理时长

- **日常模拟。** 客户被叫到时，按业务类型随机生成时长。一般业务 1 至 5 分钟，特殊业务 1 至 15 分钟。
- **固定样例。** 用 CSV 的 `service_minutes` 作为办理时长，方便大家复现同一个结果。值必须是整数：一般业务 1 至 5 分钟，特殊业务 1 至 15 分钟，均包含上下限。0、负数、小数或超上限的值都不合法。
- **有真实数据时。** 可以用柜台日志中的开始和结束时间算出时长，供随机生成时参考。

比如，样例里的 `003` 在第 1 分钟到达时有一般窗口空闲，所以马上开始办理。办理需要 2 分钟，第 3 分钟办完。

| 指标 | 算法 | `003` 的结果 |
| --- | --- | ---: |
| 等待时间 | 开始办理时间 − 到达时间 | 0 分钟 |
| 办理时长 | 结束办理时间 − 开始办理时间 | 2 分钟 |
| 逗留时间 | 结束办理时间 − 到达时间 | 2 分钟 |

### 窗口和事件

| 对象 | 需要记录什么 |
| --- | --- |
| 窗口 | 编号、一般或特殊、是否忙碌、正在办理的客户。 |
| 客户到达事件 | 到达时间、客户。 |
| 办理完成事件 | 完成时间、客户、窗口。 |

成员 2 用节点和指针手写两条队列，客户按先来先办的顺序排队。成员 3 用节点和指针手写有序事件链表，按时间取出事件。两种结构都按题目要求自己实现，避开 `std::queue`、`std::priority_queue` 和 `std::multimap`。同一分钟内，办结事件排在到达事件前；同类事件按插入顺序排列。

## 3. 排队、模拟和统计规则

### 窗口怎么分配

模拟页提供两个 `QSpinBox`，分别设置一般窗口数和特殊窗口数，默认值为 3 和 1。一般窗口数可以为 0，特殊窗口数至少为 1；特殊窗口也能办理一般业务，因此只有 1 个特殊窗口时也能办完两类客户。总窗口数 `N = 一般窗口数 + 特殊窗口数`，按设置动态创建窗口，不能在模拟逻辑中写死为 4 个。

一般窗口从 1 开始编号，特殊窗口接着编号，所有窗口编号唯一。启动时保存本次设置，运行中禁止修改，结束后才能调整并重新模拟。营业时间保留已确定的 08:00–20:00，在共用配置中统一定义。客户列表为空时，直接结束模拟，两类人数都为 0，平均逗留时间显示 `—`。

### 同一分钟怎么处理

1. **先办结。** 处理这一分钟的全部办理完成事件。记录结束时间和办理时长，释放窗口。
2. **再入队。** 处理这一分钟的全部到达事件。按照客户列表的顺序发号，再按业务类型入队。
3. **最后叫号。** 一般窗口先接一般客户。特殊窗口优先接特殊客户，特殊队列为空时可以接一般客户。同类窗口按编号从小到大叫号。

叫到客户后，将客户从队首移出，窗口设为忙碌，并按「开始办理时间 + 办理时长」安排办结。没有合适的客户时，窗口保持空闲，叫号返回空结果。特殊窗口正在办一般业务时，先办完手上的客户，再优先叫特殊客户。

### 什么时候可以到达

- **录入时。** 到达时间必须在 08:00 至 19:59 之间，对应 `arrival_minute` 为 0 至 719 的整数。手工录入、CSV 导入和随机生成都使用这个范围。
- **启动模拟时。** 再检查每位客户的到达时间。超出范围的客户要先更正或移除。
- **20:00 关门。** 停止接收新客户。此前已到达的客户继续排队和办理，结束办理时间可以晚于 20:00。

### 同一天重新保存怎么处理

1. 先检查新结果是否完整、营业日是否一致、编号是否重复、时间和办理时长是否合法。只允许保存已结束的模拟结果。
2. 查询当天已有记录数。若已有 N 条，显示「将覆盖当天已有 N 条记录，是否继续？」；默认选取消。取消后不改数据库，保留新模拟结果，供用户继续查看或稍后保存。
3. 确认后开启同一个数据库事务：删除该营业日的旧记录，再插入全部新记录，最后提交。删除和插入必须使用同一连接、同一事务；不得先提交删除。
4. 开启事务、删除、任意一条插入或提交失败，都不能报告保存成功；已开启的事务要回滚，保留数据库里的原记录和统计，并保留内存中的新模拟结果。显示失败原因，允许重试。
5. 只有提交成功后才刷新查询和统计。其他营业日以及账号表不受影响。空结果也属于覆盖：若当天有旧记录，必须确认，提交后当天显示 0 人和 `—`。

### 怎么查询、更正和统计

- **查询。** 先选营业日，再输入取号编号。显示姓名、业务类型、到达时间、开始和结束办理时间、办理时长。找不到时给出提示。
- **更正。** 可以修改姓名、业务类型或时间，按营业日和原取号编号找到要更正的记录。保存前检查 `0 ≤ 到达时间 ≤ 开始办理时间 < 结束办理时间`。再按更正后的业务类型检查办理时长。一般业务 1 至 5 分钟，特殊业务 1 至 15 分钟。保存后刷新查询结果和当天统计。
- **统计。** 按营业日查看结果。每一类分别数出当天已办完的人数，再用「该类客户的逗留时间合计 ÷ 人数」求平均值。人数为 0 时显示 `—`。关门前到达、关门后办完的客户仍计入当天。

## 4. 四人分工

下表与 [Studio 首页](studio/qml/OverviewPage.qml#L112-L169)的成员编号一致。A3 的界面有两套。运行 `a3_b5_studio` 时看 [A3View.qml](studio/qml/A3View.qml) 和 [A3Controller](studio/src/a3_controller.cpp)，运行 `a3_bank` 时看 `A3/ui/`。下文未注明的相对路径以 `A3/` 为基准。

| 成员 | GitHub 账号 | Studio 页面和功能 | 独立版对应页面 |
| --- | --- | --- | --- |
| 1 | [carefree-2502](docs/TEAM.md#carefree-2502) | 登录、客户录入、个人账号 | `customer_input_page`、`account_page` |
| 2 | [Zarken2997](docs/TEAM.md#zarken2997) | 营业厅中的号码、一般与特殊等候队列 | `member2_waiting_queue_panel` |
| 3 | [1thirteen](docs/TEAM.md#1thirteen) | 窗口、时钟、单步与模拟推进 | `bank_simulation_page` |
| 4 | [puresky271](docs/TEAM.md#puresky271) | 保存、查号、更正、分类统计及工作台集成 | `records_statistics_page`、`main_window` |

例如在营业厅查「什么时候叫号」，从成员 3 的 [`assignIdleWindows`](A3/simulation/bank_simulation.cpp#L263) 看起。查「这个窗口能叫谁」，继续看成员 2 的 [`callNext`](A3/model/member2_waiting_queue.cpp#L48)。

### 成员 1｜客户录入与系统账号

1. **提供客户类型。** 按第 8 节的骨架维护 [`model/customer.hpp`](A3/model/customer.hpp)，成员 2 和成员 3 直接引用，不能各写一份。
2. **实现三种录入方式。** 在 [`input/customer_input.hpp`](A3/input/customer_input.hpp) 声明接口，在 [`input/customer_input.cpp`](A3/input/customer_input.cpp) 实现手工录入、CSV 导入和随机生成。统一检查姓名、到达时间和业务类型。到达时间是开门后的第 0 至 719 分钟。指定办理时长必须为整数，一般业务 1–5、特殊业务 1–15 分钟；禁止 0、负数、小数和超限值。随机生成时用示例姓名。CSV 有错时指出行和字段，整次导入不生效，保留当前列表。
3. **维护固定样例。** 更新 [`data/customers.csv`](A3/data/customers.csv)，让大家能用同一批客户和指定的办理时长验算。
4. **做客户录入页面。** 建立 `ui/customer_input_page`，让用户录入、导入、随机生成和修改客户。把检查通过的客户列表交给主窗口。
5. **做系统账号。** 在 `account/` 和 `ui/` 下实现注册、登录、修改资料、改密和退出，并负责登录页与业务主窗口的切换。使用成员 4 提供的数据库连接和主窗口入口。独立调试时可以先用空窗口代替业务主窗口。
6. **验收。** 检查三种录入方式是否生成同样结构的客户列表。测试空姓名、无效到达时间、未知业务类型和办理时长超限，也要测试重复用户名、错误密码、改密、退出和重启后登录。

### 成员 2｜取号、排队和叫号

1. **提供队列接口。** 按第 8 节维护 [`model/member2_waiting_queue.hpp`](A3/model/member2_waiting_queue.hpp)，实现取号入队、按窗口类型叫号、读取队列和重置接口，交给成员 3 调用。
2. **实现取号和入队。** 在 `model/member2_waiting_queue.cpp` 手写一般队列和特殊队列。每次模拟开始时清空队列，从 `001` 连续发号。读取队列时保留原顺序。
3. **实现叫号。** 一般窗口从一般队列取客户。特殊窗口优先从特殊队列取客户，特殊队列为空时可从一般队列取客户。返回客户和原号码，找不到合适的客户就返回空结果。
4. **做等候队列面板。** 建立 `ui/member2_waiting_queue_panel`，展示两条队列的号码、排队顺序和人数，交给成员 3 嵌入模拟页面。
5. **验收。** 依次放入 `001` 一般、`002` 特殊、`003` 一般。一般窗口先叫 `001`。特殊窗口接着叫两次，依次叫到 `002` 和 `003`。再叫一次应返回空结果。

### 成员 3｜窗口办理和模拟推进

1. **实现事件链表。** 在 [`model/event_list.hpp`](A3/model/event_list.hpp) 手写有序链表，支持插入事件和取出最早事件。
2. **提供窗口和配置。** 按第 8 节维护 [`model/window.hpp`](A3/model/window.hpp)，按用户设置创建窗口。当前客户存在就表示忙碌，避免两份状态不一致。
3. **实现模拟流程。** 在 [`simulation/bank_simulation.hpp`](A3/simulation/bank_simulation.hpp) 声明模拟接口，在 [`simulation/bank_simulation.cpp`](A3/simulation/bank_simulation.cpp) 再检查到达时间为整数 0–719、窗口数合法、指定时长符合一般 1–5 或特殊 1–15 分钟；通过后推进模拟时间，调用成员 2 的队列，并记录办理时间。未指定时长才在叫号时随机生成。按第 3 节的顺序处理同一分钟的事件。
4. **做银行模拟页面。** 建立 `ui/bank_simulation_page`，让用户选择营业日，用两个 `QSpinBox` 设置窗口数，默认 3+1。显示营业时间 08:00–20:00，并按设置显示窗口。模拟中锁定日期和数量。每处理完一个时间点，更新模拟时间、窗口状态和成员 2 的队列面板。
5. **交付模拟结果。** 事件处理完、队列清空且窗口全部空闲后，把营业日和完整记录交给成员 4。
6. **验收。** 用第 6 节的样例检查开始和结束时间、办理时长，并测试同一分钟既有客户到达又有窗口办结的情况。确认每位客户只办理一次，固定样例重复运行的结果一致。

### 成员 4｜记录、统计和工程组装

1. **提供共用记录和数据库。** 按第 8 节提供 `model/record.hpp`，成员 3 直接引用。提供 SQLite 连接和建表逻辑，让成员 1 的账号模块和办理记录共用一个数据库。
2. **保存、查询和更正记录。** 按第 3 节实现覆盖确认和原子保存：显示当天已有记录数，确认后在同一个事务中删除当天旧记录、插入全部新记录并提交，失败就回滚。用营业日和取号编号查找或更正记录，检查时间和时长，成功后刷新查询和统计。
3. **做记录与统计页面。** 按营业日显示一般和特殊业务各自的人数和平均逗留时间。
4. **组装业务主窗口。** 接上录入、模拟、记录与统计三个页签和个人账号页。把创建业务主窗口的入口交给成员 1。
5. **配置并启动工程。** 创建 Qt 应用，启动成员 1 的账号流程。在 `A3/CMakeLists.txt` 中配置完整工程。
6. **验收。** 先用示例记录检查查询、更正和统计，再跑通注册、录入、模拟和统计。测试覆盖时取消、确认、空结果覆盖，以及插入中途失败的回滚。失败或取消时原记录和统计不变，成功后使用新结果。其他营业日不受影响，重启后仍能登录和查询历史记录。

## 5. 模块怎么交接

第 8 节固定了客户类型、窗口类型、时间单位、叫号接口和办理记录格式。各成员直接引用指定头文件，不能另写同名类型或自行修改参数。确需调整时，先一起更新附录及所有调用方。

| 谁交给谁 | 交付什么 |
| --- | --- |
| 成员 4 → 成员 1 | 创建业务主窗口的入口。账号和记录共用的数据库连接由成员 4 提供。 |
| 成员 1 → 主窗口 → 成员 3 | 检查过的客户列表。固定样例带办理时长。同一分钟到达的客户按列表顺序处理。 |
| 成员 3 → 成员 2 | 客户到达时传入客户，请成员 2 发号入队。窗口空闲时传入窗口类型，请成员 2 叫号。 |
| 成员 2 → 成员 3 | 叫到的客户和号码，或空结果。模拟页也可以读取两条队列的当前状态。 |
| 成员 3 → 主窗口 → 成员 4 | 营业日和本次办理记录。查询和统计使用保存后的同一批记录。 |

Studio 由 [`A3Controller::saveSimulationResult`](studio/src/a3_controller.cpp#L833) 接收本次模拟结果，调用[记录模块](A3/records/customer_records.cpp#L130)保存。下面的信号连接用于独立版 `a3_bank`。

独立版中，成员 3 的交付入口是 [`A3/ui/bank_simulation_page.hpp`](A3/ui/bank_simulation_page.hpp) 中的 `BankSimulationPage`：模拟结束后页面发出 `saveRequested()`，主窗口把 `result()` 里的营业日和 `std::vector<ServiceRecord>` 交给 [`RecordsStatisticsPage::saveSimulationResults`](A3/ui/records_statistics_page.hpp)；覆盖确认、校验和事务仍由成员 4 负责。另提供只展示该页面的独立演示目标 `member3_page_demo`（[`A3/tests/member3_page_demo.cpp`](A3/tests/member3_page_demo.cpp)），不参与主程序链接。

独立调试时，成员 1 可以用空窗口跑登录流程，成员 2 可以手工造几条客户数据，成员 3 可以提供符合第 8 节接口的临时队列实现，成员 4 可以用手工构造的记录。各自使用临时数据和临时数据库文件，临时实现不能随正式代码一起链接。

合并时先用两位客户走一遍完整流程。确认录入页的数据能传到模拟页，同一个取号编号能从队列查到办理记录。再用正式样例验收。

## 6. CSV 样例和验收结果

CSV 用 UTF-8 编码。第一行为列名，每行一位客户。日常导入用三列。

```csv
name,arrival_minute,service_type
陈晓,0,general
王宁,1,special
```

固定耗时样例见 [`data/customers.csv`](A3/data/customers.csv)。第四列 `service_minutes` 是指定的办理时长。三列格式表示未指定时长；四列格式要求每行第四列都有整数值，一般业务为 1–5，特殊业务为 1–15，包含上下限。第四列为空、0、负数、小数或超限时拒绝整次导入，指出行号和原因，保留原客户列表。

```csv
name,arrival_minute,service_type,service_minutes
陈晓,0,general,5
王宁,1,special,15
```

导入固定样例，用默认的 3 个一般窗口和 1 个特殊窗口运行模拟。下表仅对应此设置；改变窗口数后需要重新计算预期结果。表中的到达、开始和结束时间都以 08:00 为起点，单位为分钟。

| 号码 | 客户姓名 | 业务类型 | 到达 | 开始办理 | 结束办理 | 办理时长 | 逗留 |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| 001 | 陈晓 | 一般 | 0 | 0 | 5 | 5 | 5 |
| 002 | 王宁 | 特殊 | 1 | 1 | 16 | 15 | 15 |
| 003 | 李晨 | 一般 | 1 | 1 | 3 | 2 | 2 |
| 004 | 周悦 | 一般 | 6 | 6 | 10 | 4 | 4 |
| 005 | 赵明 | 特殊 | 10 | 16 | 24 | 8 | 14 |

| 业务类型 | 已办理人数 | 平均逗留时间 |
| --- | ---: | ---: |
| 一般 | 3 | `(5 + 2 + 4) / 3 ≈ 3.67` 分钟 |
| 特殊 | 2 | `(15 + 14) / 2 = 14.50` 分钟 |

| 还要验收的场景 | 预期结果 |
| --- | --- |
| 导入三列日常 CSV | 能取号和办理，办完后能查到姓名和各项时间。 |
| 姓名为空、到达时间为负数、业务类型未知或指定时长超出范围 | 指出有问题的字段，修改后可以重新导入。 |
| 指定一般时长 1、5，特殊时长 1、15 | 均可导入，开始时间严格早于结束时间。 |
| 指定时长为 0、-1、1.5、空值，一般为 6 或特殊为 16 | 均拒绝整次导入，原列表不变；绕过录入直接启动模拟时也应拦截。 |
| 改为 1 个一般窗口和 1 个特殊窗口 | 只创建两个窗口，按相同排队规则运行，每位客户只办理一次。 |
| 一般窗口为 0、特殊窗口为 1 | 两类客户都由唯一的特殊窗口按优先规则办理。 |
| 特殊窗口为 0、任一数量为负数或模拟中修改设置 | 启动前拦截无效数量，模拟中禁用设置控件。 |
| 四位一般客户同时到达，四个窗口都空闲 | 三个一般窗口各接一位，特殊窗口接第四位。 |
| 两类客户都在等，特殊窗口空闲 | 特殊窗口先叫特殊客户。 |
| 客户 19:59 到达，20:00 后办完 | 可以取号，继续办完并计入当天。 |
| 录入 07:59 或 20:00 到达的客户 | 两个时刻都超出接收新客户的时间。录入时给出提示。 |
| 某类客户人数为 0，或查询的取号编号不存在 | 该类显示 0 人和 `—`。查号时提示无记录。 |
| 用空客户列表启动 | 模拟直接结束。两类都显示 0 人和 `—`。 |
| 特殊窗口正在办一般业务，又来了特殊客户 | 先办完当前客户，再优先叫特殊客户。 |
| 两类窗口同时办完，同一分钟来了一位一般客户 | 一般窗口接手。 |
| 同一天重新模拟，保存时取消覆盖 | 提示正确的旧记录数，数据库和原统计不变，新模拟结果仍可查看。 |
| 同一天重新模拟，确认覆盖并保存成功 | 查询和统计都使用当天的新结果，其他营业日及账号数据不变。 |
| 删除旧记录后，故意让某条新记录插入失败 | 整个事务回滚，原记录完整保留，原统计不变，新结果可重试保存。 |
| 用空结果覆盖已有记录的日期 | 先确认旧记录数，提交成功后当天为 0 人和 `—`。 |
| 更正结束办理时间 | 办理时长和平均逗留时间重新计算。 |
| 把办理 8 分钟的特殊业务改为一般业务，或把开始和结束时间设为相同 | 保存时报错。一般业务最多 5 分钟，两类业务的办理时长都大于零。 |
| 注册、修改资料和密码后重启 | 新密码可登录，修改后的资料和历史记录仍可查询。 |

## 7. 构建、测试和运行

仓库使用 **C++17**、**CMake >= 3.16** 与 **Qt 6**（开发基线 Qt 6.12，CI 在 Ubuntu 与 Windows 双平台持续验证）。三个子工程均独立可构建：

### 构建各可执行程序

```bash
# 1. A3 银行业务模拟（Qt Widgets：a3_bank + 7 组 CTest）
cmake -S A3 -B build/a3 -DCMAKE_BUILD_TYPE=Release
cmake --build build/a3 --config Release
ctest --test-dir build/a3 -C Release --output-on-failure

# 2. B5 最佳任务分配（CLI b5_assignment + Qt Widgets b5_gui + 6 组 CTest）
cmake -S B5 -B build/b5 -DCMAKE_BUILD_TYPE=Release
cmake --build build/b5 --config Release
ctest --test-dir build/b5 -C Release --output-on-failure

# 3. A3-B5 Studio 统一双模块工作台（Qt Quick：a3_b5_studio + 集成/UI 回归自测）
cmake -S studio -B build/studio -DCMAKE_BUILD_TYPE=Release
cmake --build build/studio --config Release
ctest --test-dir build/studio -C Release --output-on-failure
```

> Windows 若通过 Qt MinGW 构建，建议配合 `-G Ninja`；打包独立便携版时请另建目录（如 `build/studio-dist`）运行 `windeployqt --no-translations --qmldir studio/qml`，避免污染测试构建目录。

### 一键门禁与全量自动化校验

```bash
# 代码风格、简体中文注释、A3 手写数据结构红线与仓库卫生门禁
python -X utf8 tools/gates/style_gate.py --repo-hygiene
python -X utf8 -m unittest tools/gates/test_style_gate.py -v

# 纯 C++17 独立单测（7 组）与全量 Qt6 CMake/CTest（A3 + B5 + Studio 共 14 组）
python -X utf8 tools/ci/run_cpp_checks.py --mode standalone
python -X utf8 tools/ci/run_cpp_checks.py --mode qt-cmake
```

### A3 端到端验收路径

运行 `a3_bank` 或 `a3_b5_studio` 后注册并登录，检查个人账号页与三个业务页签。导入 `A3/data/customers.csv`，启动模拟并保存。选中营业日，查询 `003` 并核对统计（一般 3 人均留 `3.67` 分钟，特殊 2 人均留 `14.50` 分钟）；更正一条记录后再确认统计已实时刷新。

## 8. 附录：共用类型和接口

以下 C++17 公共头文件已全部在 `A3/model/` 中落地并作为四个板块与 `studio/` 的统一契约。所有模块直接引用这些共用定义，不在各自模块另建一份。界面可以使用 Qt 类型，跨模块交接使用下列类型；`std::string` 中的中文统一用 UTF-8。CSV 的下划线列名在读取时转换为下面的字段名。

### `model/customer.hpp`｜成员 1 维护

```cpp
#pragma once
#include <optional>
#include <string>

namespace a3 {
enum class ServiceType { General, Special };

struct Customer {
    std::string name;
    int arrivalMinute = 0; // 距当天 08:00 的分钟数，0–719
    ServiceType serviceType = ServiceType::General;
    int ticketNumber = 0; // 0 表示未取号；入队后从 1 连续编号
    std::optional<int> fixedServiceMinutes; // 未指定时为 nullopt
};
} // namespace a3
```

`fixedServiceMinutes` 对应 CSV 的 `service_minutes`，一般为 1–5，特殊为 1–15。日常客户不提前生成办理时长。号码以整数传递，界面至少补齐三位显示，例如 1 显示为 `001`，超过 999 时完整显示。

### `model/record.hpp`｜成员 4 维护

```cpp
#pragma once
#include "customer.hpp"
#include <optional>
#include <string>

namespace a3 {
struct ServiceRecord {
    std::string businessDate; // YYYY-MM-DD，所属营业日
    int ticketNumber = 0;
    std::string name;
    ServiceType serviceType = ServiceType::General;
    int arrivalMinute = 0;
    std::optional<int> startMinute;
    std::optional<int> endMinute;
    std::optional<int> serviceMinutes;
};
} // namespace a3
```

开始前 `startMinute`、`endMinute`、`serviceMinutes` 均为空；开始办理后填写开始时间，办完后填写结束时间和实际办理时长。保存整批结果前，所有记录的这三个字段都必须有值，且 `serviceMinutes = endMinute - startMinute`，符合对应业务范围。到达时间仍须为 0–719，结束时间可以大于 720。逗留时间用 `endMinute - arrivalMinute` 计算，不重复保存。营业日和号码共同定位记录，更正时保持不变。

### `model/window.hpp`｜成员 3 维护

```cpp
#pragma once
#include "customer.hpp"
#include <optional>

namespace a3 {
enum class WindowType { General, Special };

struct SimulationConfig {
    static constexpr int openingHour = 8;
    static constexpr int businessMinutes = 12 * 60;
    int generalWindowCount = 3; // >= 0
    int specialWindowCount = 1; // >= 1
};

struct Window {
    int number = 0; // 创建时分配唯一的正整数编号
    WindowType type = WindowType::General;
    std::optional<Customer> currentCustomer;

    bool isBusy() const { return currentCustomer.has_value(); }
};
} // namespace a3
```

`ServiceType` 表示客户办理的业务，`WindowType` 表示窗口类型，二者不要混用。特殊窗口办理一般业务时，客户的 `serviceType` 仍为 `General`，按一般业务时长处理。

### `model/member2_waiting_queue.hpp`｜成员 2 维护

```cpp
#pragma once
#include "customer.hpp"
#include "window.hpp"
#include <optional>
#include <vector>

namespace a3 {
class WaitingQueue {
public:
    WaitingQueue() = default;
    ~WaitingQueue();
    WaitingQueue(const WaitingQueue&) = delete;
    WaitingQueue& operator=(const WaitingQueue&) = delete;

    Customer enqueue(Customer customer);
    std::optional<Customer> callNext(WindowType windowType);
    std::vector<Customer> generalCustomers() const;
    std::vector<Customer> specialCustomers() const;
    void clear();

private:
    struct Node; // 在 .cpp 中定义，手写节点和 next 指针
    Node* generalHead_ = nullptr;
    Node* generalTail_ = nullptr;
    Node* specialHead_ = nullptr;
    Node* specialTail_ = nullptr;
    int nextTicketNumber_ = 1;
};
} // namespace a3
```

- `enqueue`：成员 3 只在客户到达时调用一次，传入已检查且号码为 0 的客户；成员 2 发号、入队，返回带号码的客户。其余字段原样保留，包括固定样例时长。
- `callNext`：只向空闲窗口叫号。一般窗口只取一般队列；特殊窗口先取特殊队列，空时再取一般队列。取出后从队列删除，返回的客户保留原号码。没有合适客户就返回 `std::nullopt`，不改队列、不消耗号码。
- `generalCustomers`、`specialCustomers`：返回从队首到队尾的副本，供界面展示，不改变顺序。`std::vector` 只用于传递副本，内部队列仍须手写链表。
- `clear`：释放两条链表的所有节点，清空首尾指针，将下一号码重置为 1。每次新模拟前调用；析构也要释放节点。

成员 3 调用顺序示例：

```cpp
a3::WaitingQueue queue;
queue.clear();
a3::Customer customer;
customer.name = "Chen";
customer.arrivalMinute = 0;
customer.serviceType = a3::ServiceType::General;
auto numbered = queue.enqueue(customer); // 到达时取号，numbered.ticketNumber == 1
auto called = queue.callNext(a3::WindowType::General);
if (called) {
    // 填写开始时间、占用窗口，再安排办理完成事件。
}
```

按时间排序和同分钟分批处理由成员 3 负责，成员 2 不推进模拟时间。独立测试可以替换实现，但参数类型、字段名和返回值必须保持一致。
