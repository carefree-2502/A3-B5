# B5 最佳任务分配方案

本目录实现课程设计题目「最佳任务分配方案」的 C++17 命令行工程：给定 `n` 名人员与 `m` 项课题任务（`n >= m`），每人至多承担 1 项任务，求总经费最省的分配方案。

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

## 成员 2：求解控制、搜索事件与搜索面板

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

## 图形界面（B5 GUI）

- 主窗口 `b5::MainWindow`（`ui/main_window.hpp/.cpp`）：顶部选择搜索策略、点击「求解」/「取消」；页签为「矩阵与结果」（左：成员 1 的矩阵录入页；右：成员 1 的结果页）、「搜索过程」（默认接入成员 2 的搜索面板）、「性能对比」（四种策略的最优费用、节点计数与中位数耗时，见下文「性能对比」）。
- 图形入口 `app/gui_main.cpp`，CMake 目标 `b5_gui`；命令行程序 `b5_assignment`、核心库 `b5_core`、Qt 组件库 `b5_qt_components`、测试都保持独立目标。
- 构建与运行（仓库根目录）：

```bash
cmake -S B5 -B build/b5 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/b5 --target b5_gui
./build/b5/b5_gui
ctest --test-dir build/b5 --output-on-failure
```

  - Windows 下运行 `b5_gui.exe` 需要 Qt 的 `bin` 目录在 `PATH` 中（或在 Qt Creator 里用对应 kit 运行）；构建时会把 `B5/data` 复制到可执行文件旁，界面上的「加载样例」可直接使用。
  - 也可以 `b5_gui <费用文件>` 预载入一个矩阵文件。

## 剩余工作与三人分工

以现有命令行版本为起点。费用矩阵、文件与终端输入、四种求解策略、文本输出和核心单测已经完成。接下来交付 Qt 桌面界面、搜索过程演示、可复现的性能对比和完整的构建验收。

### 成员 1｜矩阵录入和结果页面

1. **做矩阵编辑页。** 在 `ui/cost_input_page.hpp/.cpp` 提供人数、任务数和费用表格。检查 `n >= m > 0`，费用为非负整数且在 `int` 范围内。未填写的格子提示补填，支持定位错误行列。
2. **接入导入和随机生成。** 复用 `input/` 的文件校验逻辑，提供加载样例和导入文件。导入失败时保留当前编辑内容。随机生成支持尺寸、费用范围和种子，同一组参数和种子应生成相同矩阵。
3. **交付已校验的矩阵。** 使用现有 `b5::CostMatrix`，向成员 3 提供矩阵快照及锁定编辑的页面接口。界面行列从 1 开始编号，底层索引沿用现有约定。
4. **做结果页。** 在 `ui/result_page.hpp/.cpp` 显示任务、人员、单项费用、总费用和未分配人员。接收本次矩阵快照和成员 2 提供的求解状态及结果。仅在求解完成时把总费用标为最优。
5. **验收。** 分别手工录入和导入 4×3 样例，结果页显示费用 6、2、1，合计 9，人员 4 未分配。错误文件导入、空单元格和超范围费用要给出清楚的提示。向成员 3 交付两个页面、接入说明和测试结果。

### 成员 2｜求解控制和搜索过程展示

1. **给现有求解器增加可选控制接口。** 在 `solver/assignment_solver.hpp/.cpp` 提供进度事件和取消检查，保留现有命令行调用方式。与成员 3 先确定数据接口，运行结果要能区分完成、取消和错误。
2. **记录可解释的搜索事件。** 小规模输入优先展示基础回溯和分支限界的选人、回溯、发现更优方案与剪枝，提供当前费用、下界或剪枝原因所需的数据。大规模输入限制事件缓存及刷新频率，界面以统计汇总为主。
3. **做搜索面板。** 在 `ui/search_panel.hpp/.cpp` 展示当前分配路径、已访问节点和剪枝数。小规模演示支持逐步播放、暂停和继续，取消求解由成员 3 将请求转发给求解器。
4. **补核心回归和算法说明。** 在 `tests/` 覆盖取消、重复运行和关闭事件记录的行为。说明四种策略的时间和空间开销，写清 DFS 的进入、剪枝与评估节点，以及 A* 的出队与生成节点各自如何统计，供成员 3 写性能报告。
5. **验收。** 原有四种策略单测继续通过，演示能看到分支限界至少剪掉一个分支，开关事件记录不改变最优费用。取消后可重新求解。向成员 3 交付控制接口、搜索面板与统计定义。

### 成员 3｜主窗口、性能对比和工程交付

1. **先搭建可集成的应用。** 新建 `B5/CMakeLists.txt` 和 GUI 入口，把核心库、原命令行程序、Qt 界面和测试设成独立目标。对齐现有 CI 检查，让纯 C++ 检查继续构建命令行程序，通过 CMake 构建和测试 GUI。
2. **组装主窗口。** 在 `ui/main_window.hpp/.cpp` 接入成员 1 的录入与结果页，以及成员 2 的搜索面板。主窗口负责选择策略、在后台使用矩阵快照求解、更新界面、取消与窗口关闭时的任务清理。
3. **接通求解状态。** 运行期间锁定输入和重复启动，完成、取消或出错后恢复操作。编辑矩阵后清除旧结果或明确标注其对应的输入，避免将旧分配显示在新矩阵上。
4. **做性能对比。** 用同一批矩阵运行现有四种策略，展示最优费用、各策略的节点计数和求解耗时。关闭过程展示，使用同一 Release 构建重复计时并记录中位数，排除文件读取和界面刷新。对于并列最优解，对比最优费用并分别检查方案是否合法。超时或取消单独标记。
5. **汇总验收和报告。** 收齐成员 1 的样例与种子、成员 2 的复杂度说明和节点统计口径，记录编译环境、命令、测试数据及实测结果。复核干净构建、CTest、原 CLI 和 GUI 的完整流程，提供运行说明与展示截图。

### 交接顺序

1. 三人先对齐矩阵快照、进度事件和求解结果的接口。成员 3 搭建 CMake 和主窗口骨架，成员 1、2 并行开发自己的模块。
2. 先跑通「录入或导入 → 选择算法 → 求解 → 显示结果」，用 4×3 样例核对最小费用 9。
3. 接入过程演示、取消和性能对比，再验证无效输入、并列最优解和取消后重跑，最后汇总报告。

## 接口约定（成员 1 / 2 / 3 对齐，成员 3 起草）

以下接口是当前代码已按之实现或预留的契约，改动前请先在 Issue 中说明。

### 矩阵快照（成员 1 → 成员 3）

- 入口：`std::optional<CostMatrix> CostInputPage::matrixSnapshot(QString& errorMessage)`（`ui/cost_input_page.hpp`）。
- 返回值是**值拷贝**的快照；主窗口在点击「求解」时取一次并保存，后台线程只读这份快照，求解结束前不重新读取界面表格。
- 开始求解前调用 `CostInputPage::setEditingLocked(true)` 锁定录入页；完成、取消或出错后解锁。
- 任何尺寸或单元格改动都会发出 `CostInputPage::matrixChanged()`；主窗口收到后同步清除结果页、搜索面板与性能对比页中的旧结果并提示需要重新求解，避免把旧分配或旧统计显示在新矩阵上。

### 进度事件与取消（成员 2 ↔ 成员 3）

- 类型在 [`model/assignment_result.hpp`](model/assignment_result.hpp) 与 [`solver/assignment_solver.hpp`](solver/assignment_solver.hpp)：`SolveStatus`、`SearchEventKind`、`PruneReason`、`SearchEvent` 与 `SolveOptions`。
- 成员 2 的受控入口：

```cpp
AssignmentResult solveAssignment(const CostMatrix& cost, SolveMode mode,
                                 const SolveOptions& options);
```

  原有两参数 `AssignmentResult solveAssignment(const CostMatrix&, SolveMode)` 保持不变，命令行程序继续使用。
- `SolveOptions::onEvent(const SearchEvent&)` 在求解线程内同步调用，**回调中不得直接操作界面对象**；界面通过排队信号刷新，或在求解返回后使用 `result.events` 缓存。
- `SolveOptions::shouldCancel()` 返回 `true` 表示请求取消；求解器在 DFS 节点入口、候选人员前以及 A* 出队与生成候选前检查，并返回 `SolveStatus::Cancelled`。
- 本次主窗口使用 `recordEvents = true`、`maxEvents = 1024` 与读取取消标志的 `shouldCancel`；求解完成后把 `events` 与截断标志交给 `SearchPanel` 回放。
- 事件类型：`EnterNode` / `ChoosePerson` / `Backtrack` / `NewBest` / `Prune`；`SearchEvent` 带当前任务、人员、`currentCost`、`lowerBound`、`pruneReason`、`bestCost`、`hasBest` 及累计 `expandedNodes` / `generatedNodes` / `prunedBranches`，足够搜索面板重建当前分配路径和统计。
- `maxEvents` 为 0 表示不限；超过上限后只计数并置 `eventsTruncated = true`，不再缓存或回调。
- 完整语义、统计口径与集成步骤见 [`docs/member2_search_design.md`](docs/member2_search_design.md)。

### 求解结果（成员 2 → 成员 3 → 成员 1）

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
- 性能对比核心调用成员 2 的受控入口（`recordEvents = false` 关闭事件构造），在节点粒度响应取消，并按批次采样时钟以支持单次超时中途打断，避免大矩阵求解卡死且不扭曲中位数耗时。主窗口求解同样使用成员 2 的受控入口，可按节点取消并记录事件。
