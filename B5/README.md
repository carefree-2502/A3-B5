# B5 最佳任务分配方案

**[四人分工与源码导航](../docs/TEAM.md)** · [本题职责与协作接口](#四人分工)

本目录提供 C++17 求解核心、命令行程序 `b5_assignment` 和独立图形程序 `b5_gui`。[Studio](../studio/qml/B5View.qml) 使用同一份求解核心。给定 `n` 名人员与 `m` 项课题任务（`n >= m`），每人至多承担 1 项任务，求总经费最省的分配方案。

核心设计严格对应原题两项要求：

1. **采用 STL 一维向量类构造二维向量矩阵**：`b5::CostMatrix` 底层仅持有一个连续的 `std::vector<int>`，通过行主序映射 `index = person * cols + task` 封装二维读写与越界检查。
2. **搜索状态空间树求解**：默认使用带动态列最小可采纳下界的 **DFS 分支限界（`bnb`）**，同时保留朴素 DFS（`naive`）、上界剪枝 DFS（`prune`）与 Best-First 分支限界 / A*（`astar`），便于教学对比与差分自测。

## 目录结构

| 目录 | 主要文件 | 职责 |
| --- | --- | --- |
| `model/` | `cost_matrix.hpp`、`assignment_result.hpp`、`performance.hpp` | 基于单块一维 `std::vector<int>` 的 `CostMatrix`、搜索策略枚举 `SolveMode` 与结果结构 `AssignmentResult`（含成员 2 的 `SolveStatus`、`SearchEvent` 等事件类型）；`performance.hpp` 定义性能对比结果与方案合法性校验。 |
| `input/` | `cost_input.hpp`、`cost_input.cpp` | 从文件、标准输入流或交互终端读取 `n`、`m` 及非负整数费用矩阵，校验 `n >= m > 0` 与格式完整性。 |
| `solver/` | `assignment_solver.hpp`、`assignment_solver.cpp` | 状态空间树求解器（`naive` / `prune` / `bnb` / `astar`）、动态列最小下界计算，以及成员 2 的 `SolveOptions` 控制接口（取消检查、搜索事件、缓存上限）。 |
| `output/` | `assignment_output.hpp`、`assignment_output.cpp` | 打印 1-based 费用矩阵、最佳任务分配方案、最小总费用以及多策略节点统计对比表。 |
| `ui/` | `cost_input_page.*`、`result_page.*`、`search_panel.*`、`main_window.*`、`performance_page.*`、`page_style.hpp` | 成员 1 的矩阵录入/结果页面、成员 2 的搜索过程面板（路径、节点统计、逐事件回放与取消信号），以及成员 3 的主窗口与性能对比页。 |
| `app/` | `main.cpp`、`gui_main.cpp` | 命令行入口（文件参数、管道重定向、交互菜单）与图形界面入口（`b5_gui` 目标）。 |
| `tests/` | `test_b5_assignment.cpp`、`test_member1_pages.cpp`、`test_member2_solver_control.cpp`、`test_member2_search_panel.cpp`、`test_member3_performance.cpp`、`test_member3_window.cpp` | 核心求解器回归、成员 1 页面 offscreen 测试、成员 2 控制接口/事件回归与搜索面板 offscreen 测试、成员 3 性能对比与主窗口测试（Qt 测试使用 `QT_QPA_PLATFORM=offscreen`）。 |
| `docs/` | `member2_search_design.md` | 成员 2 交付说明：状态与事件语义、节点统计口径、四策略时间/空间开销、面板接口与成员 3 集成步骤。 |
| `data/` | `assignment.txt` | 4 人、3 项任务的默认费用样例。 |

## 样例数据与预期结果

`data/assignment.txt` 首行是人数 `n` 和任务数 `m`，接下来有 `n` 行，每行 `m` 个非负整数费用。第 `i` 行第 `j` 列表示人员 `i` 完成任务 `j` 的经费。

- 最低总费用：`9`
- 分配方案：任务 1 -> 人员 2（费用 6），任务 2 -> 人员 1（费用 2），任务 3 -> 人员 3（费用 1）
- 四种策略在官方 `4×3` 样例上的状态空间树规模：
  - `naive`：展开 `41` 个节点（完整 `1 + 4 + 12 + 24` 树）
  - `prune`：展开 `13`，剪枝 `14`，评估总计 `27`
  - `bnb`（默认）：展开 `9`，剪枝 `8`，评估总计 `17`
  - `astar`：出队 `4`，生成总计 `10`

## 编译与运行

在仓库根目录执行：

```bash
mkdir -p build
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -I B5 \
  B5/app/main.cpp B5/input/cost_input.cpp B5/solver/assignment_solver.cpp B5/output/assignment_output.cpp \
  -o build/b5_assignment.exe
```

常用运行方式：

```bash
# 1. 指定文件直接求解（附带搜索统计）
./build/b5_assignment.exe B5/data/assignment.txt --stats

# 2. 一次性对比四种状态空间树搜索策略
./build/b5_assignment.exe B5/data/assignment.txt --mode all

# 3. 通过标准输入重定向求解
./build/b5_assignment.exe < B5/data/assignment.txt

# 4. 无参数在交互终端运行（弹出菜单，支持默认样例/指定文件/手工录入）
./build/b5_assignment.exe
```

## 求解控制与搜索事件

原有两参 `solveAssignment(cost, mode)` 保持不变；需要取消检查或搜索事件时传入 `b5::SolveOptions`：

```cpp
b5::SolveOptions options;
options.recordEvents = true;      // 默认 false，不改变原搜索路径与统计
options.maxEvents = 1024;         // 0 表示不限；超出后截断并置 eventsTruncated
options.shouldCancel = []() { return cancelFlag.load(); };
options.onEvent = [](const b5::SearchEvent& event) { /* 记录或转发到 GUI 线程 */ };
b5::AssignmentResult result = b5::solveAssignment(matrix, mode, options);
```

- `result.status` 区分 `Completed` / `Cancelled` / `InvalidInput`；取消时 `feasible = false`，已找到的方案仅作展示，不保证最优。
- 事件包括 `EnterNode`、`ChoosePerson`、`Backtrack`、`NewBest`、`Prune`，携带当前费用、下界、剪枝原因、路径前缀与节点统计快照。
- `b5::SearchPanel` 展示当前分配路径、节点统计与事件日志，支持逐步播放、暂停、继续、单步；点击“取消求解”只发出 `cancelRequested` 信号，由主窗口转发给求解器。
- 完整接口、统计口径与成员 3 集成说明见 [`docs/member2_search_design.md`](docs/member2_search_design.md)。

## 门禁与自测

```bash
python -X utf8 tools/gates/style_gate.py --repo-hygiene
python -X utf8 -m unittest tools/gates/test_style_gate.py -v
python -X utf8 tools/ci/run_cpp_checks.py --mode standalone
python -X utf8 tools/ci/run_cpp_checks.py --mode qt-cmake
```

## 独立图形界面（B5 GUI）

- 主窗口 `b5::MainWindow`（`ui/main_window.hpp/.cpp`）：顶部选择搜索策略、点击「求解」/「取消」；页签为「矩阵与结果」（左：成员 1 的矩阵录入页；右：成员 1 的结果页）、「搜索过程」（默认接入成员 2 的搜索面板）、「性能对比」（四种策略的最优费用、节点计数与中位数耗时，见下文「性能对比」）。
- 图形入口 `app/gui_main.cpp`，CMake 目标 `b5_gui`；命令行程序 `b5_assignment`、核心库 `b5_core`、Qt 组件库 `b5_qt_components`、测试都保持独立目标。
- 构建与运行（仓库根目录）：

```bash
cmake -S B5 -B build/b5 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/b5
./build/b5/b5_gui
ctest --test-dir build/b5 --output-on-failure
```

  - Windows 下运行 `b5_gui.exe` 需要 Qt 的 `bin` 目录在 `PATH` 中（或在 Qt Creator 里用对应 kit 运行）；构建时会把 `B5/data` 复制到可执行文件旁，界面上的「加载样例」可直接使用。
  - 也可以 `b5_gui <费用文件>` 预载入一个矩阵文件。

## 四人分工

所有路径以 `B5/` 为基准，Studio 文件另标。按页面查源码和测试用例，见[四人分工与源码导航](../docs/TEAM.md)。

| 成员 | GitHub 账号 | 主要职责 | 文件入口 |
| --- | --- | --- | --- |
| 1 | [carefree-2502](../docs/TEAM.md#carefree-2502) | 编辑和校验矩阵、样例导入、随机生成、输入锁定、分配清单和未分配人员 | [录入页](ui/cost_input_page.cpp) · [结果页](ui/result_page.cpp) · [Studio 矩阵与结果](../studio/qml/B5View.qml#L167-L638) |
| 2 | [Zarken2997](../docs/TEAM.md#zarken2997) | 定义受控求解接口和搜索事件，维护回放操作、路径日志及节点统计口径 | [控制参数](solver/assignment_solver.hpp#L34) · [事件定义](model/assignment_result.hpp#L27) · [搜索面板](ui/search_panel.cpp) · [Studio 回放](../studio/src/b5_controller.cpp#L595-L730) |
| 3 | [1thirteen](../docs/TEAM.md#1thirteen) | 组装主窗口、启动和回收后台线程、转发取消、计时、独立验算、配置 GUI 构建 | [主窗口](ui/main_window.cpp) · [性能核心](model/performance.cpp) · [性能页](ui/performance_page.cpp) · [Studio 对比](../studio/src/b5_controller.cpp#L731) · [构建](CMakeLists.txt) |
| 4 | [puresky271](../docs/TEAM.md#puresky271) | 一维矩阵封装、四种搜索策略、下界、节点取消检查、命令行、树画布和跨平台交付 | [矩阵](model/cost_matrix.hpp) · [求解器](solver/assignment_solver.cpp) · [命令行](app/main.cpp) · [Studio 树画布](../studio/src/b5_tree_canvas.cpp) |

### 一次求解怎样交接

1. 成员 1 的页面检查输入，成员 3 获取本次矩阵快照，锁定编辑并启动后台任务。矩阵容器由成员 4 维护。
2. 成员 4 的求解器决定选人、回溯和剪枝。成员 2 的事件接口记录这些动作。成员 3 通过取消回调传递停止请求。
3. 求解完成后，成员 3 把结果送回界面。成员 1 展示分配，成员 2 负责回放。Studio 中，成员 4 的画布把回放路径画成树。
4. 性能对比单独执行。成员 3 对同一矩阵运行四种策略，关闭事件记录，分别校验返回方案并比较费用。4×3 样例最小费用为 9，按任务顺序分配给人员 2、1、3，人员 4 空闲。

## 接口约定

以下 `CostInputPage`、`MainWindow`、`ResultPage` 和 `SearchPanel` 属于独立版。Studio 的对应入口是 [`B5View.qml`](../studio/qml/B5View.qml) 和 [`B5Controller`](../studio/src/b5_controller.cpp)。两套界面共用 `CostMatrix`、`SolveOptions` 和 `AssignmentResult`。

### 矩阵快照（成员 1 → 成员 3）

- 入口：`std::optional<CostMatrix> CostInputPage::matrixSnapshot(QString& errorMessage)`（`ui/cost_input_page.hpp`）。
- 返回值是**值拷贝**的快照；主窗口在点击「求解」时取一次并保存，后台线程只读这份快照，求解结束前不重新读取界面表格。
- 开始求解前调用 `CostInputPage::setEditingLocked(true)` 锁定录入页；完成、取消或出错后解锁。
- 任何尺寸或单元格改动都会发出 `CostInputPage::matrixChanged()`；主窗口收到后同步清除结果页、搜索面板与性能对比页中的旧结果并提示需要重新求解，避免把旧分配或旧统计显示在新矩阵上。

### 进度事件与取消（成员 2、3、4）

- 类型在 [`model/assignment_result.hpp`](model/assignment_result.hpp) 与 [`solver/assignment_solver.hpp`](solver/assignment_solver.hpp)：`SolveStatus`、`SearchEventKind`、`PruneReason`、`SearchEvent` 与 `SolveOptions`。
- 成员 2 维护控制参数和事件格式，成员 3 设置回调，成员 4 的求解器在搜索过程中读取参数。三参数重载如下。

```cpp
AssignmentResult solveAssignment(const CostMatrix& cost, SolveMode mode,
                                 const SolveOptions& options);
```

  原有两参数 `AssignmentResult solveAssignment(const CostMatrix&, SolveMode)` 保持不变，命令行程序继续使用。
- `SolveOptions::onEvent(const SearchEvent&)` 在求解线程内同步调用，**回调中不得直接操作界面对象**；界面通过排队信号刷新，或在求解返回后使用 `result.events` 缓存。
- `SolveOptions::shouldCancel()` 返回 `true` 表示请求取消；求解器在 DFS 节点入口、候选人员前以及 A* 出队与生成候选前检查，并返回 `SolveStatus::Cancelled`。
- 单次求解时，[独立版主窗口](ui/main_window.cpp#L228-L241)最多缓存 1024 条事件，[Studio 控制器](../studio/src/b5_controller.cpp#L518-L528)最多缓存 2048 条。上限只影响回放可见的前缀，搜索仍可继续。
- 事件类型：`EnterNode` / `ChoosePerson` / `Backtrack` / `NewBest` / `Prune`；`SearchEvent` 带当前任务、人员、`currentCost`、`lowerBound`、`pruneReason`、`bestCost`、`hasBest` 及累计 `expandedNodes` / `generatedNodes` / `prunedBranches`，足够搜索面板重建当前分配路径和统计。
- `maxEvents` 为 0 表示不限；超过上限后只计数并置 `eventsTruncated = true`，不再缓存或回调。
- 完整语义、统计口径与集成步骤见 [`docs/member2_search_design.md`](docs/member2_search_design.md)。

### 求解结果（成员 4 的方案和成员 2 的事件由成员 3 分发）

- `AssignmentResult::status` 区分 `NotRun` / `Completed` / `Cancelled` / `InvalidInput`；`feasible` 仅在 `Completed` 且找到完整方案时为 true；`Cancelled` 时保留取消前当前最好方案，但不保证最优。
- 成员 1 的 `ResultPage` 提供 `setCompletedResult(matrix, result)`、`setCancelled()`、`setError(message)`、`clear()`；主窗口只在完成时以本次矩阵快照调用 `setCompletedResult`。
- 求解完成前不显示最优费用；取消、失败或矩阵改动后清除旧结果。

### 主窗口（成员 3）

- `b5::MainWindow`（`ui/main_window.hpp`）提供 `costInputPage()`、`resultPage()`、`performancePage()`、`currentMode()`、`isSolving()`、`setSearchPanel(QWidget*)`，信号 `solveStarted(SolveMode)`、`solveFinished(SolveStatus)`。
- 构造函数默认通过 `setSearchPanel()` 接入成员 2 的 `SearchPanel`（「搜索过程」页签）；传入 `nullptr` 时恢复占位提示，也可替换为其他面板。
- 主窗口求解使用 `SolveOptions` 记录事件并按节点响应取消，搜索面板的「取消求解」信号转发给求解线程的取消标志；运行中禁用策略选择与录入页、只允许取消；窗口关闭时请求取消并等待后台任务结束再销毁。

### 性能对比（成员 3）

- 核心在 [`model/performance.hpp`](model/performance.hpp) 与 [`model/performance.cpp`](model/performance.cpp)：
  - `validateAssignment(cost, result, error)` 独立校验方案：任务数量、人员范围与唯一性、方案总费用等于 `result.minCost`；
  - `runPerformanceComparison(snapshot, options, cancelRequested, onStrategyFinished)` 用**同一份矩阵快照**依次运行 `naive` / `prune` / `bnb` / `astar`，只对 `solveAssignment` 调用本身计时（不含矩阵读取、界面刷新与过程展示），每个策略重复 `options.repetitions` 次取中位数；单次耗时超过 `options.timeoutMilliseconds` 记为该策略「超时」并跳过剩余重复；`cancelRequested` 返回 true 后当前与后续策略标为「取消」；
  - `PerformanceReport` 汇总四种策略的最优费用是否一致、完成策略的方案是否全部合法、是否存在并列最优方案（多个策略给出不同方案但费用相同），供界面摘要显示。
- 界面 [`ui/performance_page.hpp`](ui/performance_page.hpp) / [`.cpp`](ui/performance_page.cpp)：顶部设置重复次数（1–20，默认 5）与单次超时（100–600000 ms，默认 30000），点击「开始对比」由主窗口取矩阵快照后启动后台线程；表格列出策略、状态、最优费用、展开节点、剪枝分支、生成节点、中位数耗时与方案校验；取消、超时与失败分别标记，不混入完成结果；页面关闭时请求取消并等待后台线程结束。
- 性能对比核心调用四种策略共用的受控入口（`recordEvents = false` 关闭事件构造），在节点粒度响应取消，并按批次采样时钟以支持单次超时中途打断，避免大矩阵求解卡死且不扭曲中位数耗时。单次求解也通过同一入口检查取消请求，并额外记录回放事件。
