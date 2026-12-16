# B5 最佳任务分配方案

本目录实现课程设计题目「最佳任务分配方案」的 C++17 命令行工程：给定 `n` 名人员与 `m` 项课题任务（`n >= m`），每人至多承担 1 项任务，求总经费最省的分配方案。

核心设计严格对应原题两项要求：

1. **采用 STL 一维向量类构造二维向量矩阵**：`b5::CostMatrix` 底层仅持有一个连续的 `std::vector<int>`，通过行主序映射 `index = person * cols + task` 封装二维读写与越界检查。
2. **搜索状态空间树求解**：默认使用带动态列最小可采纳下界的 **DFS 分支限界（`bnb`）**，同时保留朴素 DFS（`naive`）、上界剪枝 DFS（`prune`）与 Best-First 分支限界 / A*（`astar`），便于教学对比与差分自测。

## 目录结构

| 目录 | 主要文件 | 职责 |
| --- | --- | --- |
| `model/` | `cost_matrix.hpp`、`assignment_result.hpp` | 基于单块一维 `std::vector<int>` 的 `CostMatrix`、搜索策略枚举 `SolveMode`、结果结构 `AssignmentResult` 与成员 2 新增的 `SolveStatus` / `SearchEvent` 等事件类型。 |
| `input/` | `cost_input.hpp`、`cost_input.cpp` | 从文件、标准输入流或交互终端读取 `n`、`m` 及非负整数费用矩阵，校验 `n >= m > 0` 与格式完整性。 |
| `solver/` | `assignment_solver.hpp`、`assignment_solver.cpp` | 状态空间树求解器（`naive` / `prune` / `bnb` / `astar`）、动态列最小下界计算，以及成员 2 的 `SolveOptions` 控制接口（取消检查、搜索事件、缓存上限）。 |
| `output/` | `assignment_output.hpp`、`assignment_output.cpp` | 打印 1-based 费用矩阵、最佳任务分配方案、最小总费用以及多策略节点统计对比表。 |
| `ui/` | `cost_input_page.hpp/.cpp`、`result_page.hpp/.cpp`、`search_panel.hpp/.cpp`、`page_style.hpp` | 成员 1 的矩阵录入/结果页面与成员 2 的搜索过程面板（路径、节点统计、逐事件回放与取消信号）。 |
| `app/` | `main.cpp` | 双模式命令行入口：支持文件参数、管道重定向以及无参交互终端菜单。 |
| `tests/` | `test_b5_assignment.cpp`、`test_member1_pages.cpp`、`test_member2_solver_control.cpp`、`test_member2_search_panel.cpp` | 核心求解器回归、成员 1 页面 offscreen 测试、成员 2 控制接口/事件回归与搜索面板 offscreen 测试。 |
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
