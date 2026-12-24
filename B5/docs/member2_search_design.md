# 成员 2 交付说明：求解控制、搜索事件与搜索面板

本文档说明成员 2（`Zarken2997`）维护的控制接口、事件、搜索面板和计数口径。成员 3 负责后台任务与性能对比，成员 4 负责搜索决策、节点取消检查和 Studio 树画布。页面与代码对应关系见[四人分工](../../docs/TEAM.md#zarken2997)。

## 1. 控制接口与结果状态

### 1.1 数据结构（`B5/model/assignment_result.hpp`）

- `SolveStatus`：`NotRun`（尚未求解）、`Completed`（搜索完整结束）、`Cancelled`（求解被取消）、`InvalidInput`（输入矩阵无效）。
- `SolveMode`：保留原有的 `NaiveDfs`、`CostPrunedDfs`、`BranchAndBoundDfs`、`BestFirstAStar`。
- `SearchEventKind`：`EnterNode`、`ChoosePerson`、`Backtrack`、`NewBest`、`Prune`。
- `PruneReason`：`None`、`UpperBound`（上界剪枝）、`LowerBound`（动态列最小下界剪枝）。
- `SearchEvent` 字段：
  - `kind`、`mode`：事件种类与求解策略；
  - `task`、`person`：0-based 任务下标与人员下标（剪枝事件中为被剪掉的候选人员，人员下标只对 `ChoosePerson`、`Prune`、`Backtrack` 有意义）；
  - `depth`：事件对应的路径长度（当前已确认分配的任务数，含候选时为任务下标加一）；
  - `currentCost`：DFS 为当前路径累计费用，A* 为节点 `g` 值；`lowerBound`：A* 为启发下界 `h`，分支限界剪枝事件为剩余任务列最小下界；
  - `bestCost`、`hasBest`：事件发生时的当前最优费用与是否已有完整方案；
  - `pruneReason`：剪枝原因；
  - `path`：从任务 0 开始的当前路径前缀（任务下标 -> 人员下标）；选人与剪枝事件包含候选人员；
  - `expandedNodes`、`generatedNodes`、`prunedBranches`：事件发出时的统计快照，供面板回放。
- `AssignmentResult` 在原有字段基础上新增：
  - `status`：结果状态；`feasible` 仅在正常完成且找到完整方案时为 `true`；
  - `totalEvents`：本次搜索产生的完整事件总数（不受缓存上限影响）；
  - `eventsTruncated`：事件是否因超过上限而被截断；
  - `events`：实际缓存的事件列表（仅在 `recordEvents` 为 `true` 时写入）。

### 1.2 求解选项（`B5/solver/assignment_solver.hpp`）

```cpp
struct SolveOptions {
    bool recordEvents = false;
    std::size_t maxEvents = 1024;
    std::function<void(const SearchEvent&)> onEvent;
    std::function<bool()> shouldCancel;
};

AssignmentResult solveAssignment(const CostMatrix& cost, SolveMode mode,
                                 const SolveOptions& options);
```

- 保留原有两参签名 `solveAssignment(cost, mode)`，内部等价于传入默认 `SolveOptions`（关闭事件记录、无回调、不可取消），命令行程序 `app/main.cpp` 无需修改。
- `recordEvents = false` 且未设置 `onEvent` 时走原搜索路径，不构造事件，搜索统计与最优费用完全不变。
- `maxEvents = 0` 表示不限制事件数量；`maxEvents > 0` 时第 `maxEvents` 条之后的事件只计入 `totalEvents`，同时置 `eventsTruncated = true`，不再缓存也不再回调，避免大输入拖慢搜索或挤占界面内存。
- `onEvent` 在求解线程同步回调，适合小规模逐步展示或仅统计汇总；调用方若从工作线程更新界面，应通过队列连接或 `QMetaObject::invokeMethod` 转到 GUI 线程。
- `shouldCancel` 在每个 DFS 节点入口、每个候选人员前，以及 A* 每次出队前和生成候选前检查。触发后返回 `status = Cancelled`、`feasible = false`；若取消前已找到完整方案，`minCost` 与 `taskToPerson` 保留该方案供展示，但不得标记为已验证最优。取消后可立即用新的 `SolveOptions` 重新求解。
- 矩阵无效（空矩阵、行数小于列数、存在负费用）时返回 `status = InvalidInput`、`feasible = false`，不产生事件。

### 1.3 状态语义

| 状态 | 触发条件 | feasible | minCost / taskToPerson |
| --- | --- | --- | --- |
| `Completed` | 搜索完整结束 | 找到完整方案（合法矩阵下必然为 true） | 已验证最优 |
| `Cancelled` | `shouldCancel` 返回 true | 恒为 false | 取消前最好方案（可能为空，不保证最优） |
| `InvalidInput` | 矩阵校验失败 | false | 0 / 空 |

## 2. 事件触发时机

| 事件 | DFS（naive / prune / bnb） | A*（BestFirst） |
| --- | --- | --- |
| `EnterNode` | 每次进入 `dfs(task, cost)` 时；`depth = task`，`path` 为已分配前缀 | 每次从 frontier 出队并展开节点时；`depth = assign.size()`，`path` 为出队节点路径 |
| `ChoosePerson` | 通过剪枝检查后选中人员、进入递归前；`depth = task + 1`，`path[task] = person` | 生成子节点并入队时；`depth = task + 1`，`path` 为子节点路径 |
| `Backtrack` | 递归返回、撤销选人后；`task` 为刚撤销的任务，`depth = task` | 不产生 |
| `NewBest` | 叶节点发现更优完整方案时；`bestCost = currentCost` | 弹出完整方案（目标节点）时；A* 首次弹出即最优 |
| `Prune` | 上界策略 `nextCost >= minCost`（`UpperBound`）或分支限界 `nextCost + lowerBound >= minCost`（`LowerBound`）；`path` 含候选人员 | 不产生 |

事件数量与统计的关系（由成员 2 测试校验）：

- `EnterNode` 事件数 == `expandedNodes`；`Prune` 事件数 == `prunedBranches`；
- DFS 正常完成时 `ChoosePerson` 事件数 == `Backtrack` 事件数 == `expandedNodes - 1`；
- A* 正常完成时 `ChoosePerson` 事件数 == `generatedNodes - 1`，`Backtrack` 与 `Prune` 事件数为 0；
- 每次搜索至少产生一条 `NewBest` 事件（合法矩阵下）。

## 3. 节点统计口径（供性能报告使用）

记号：`n` 为人员数、`m` 为任务数且 `n >= m`；完整搜索树叶节点数为 `P(n, m) = n! / (n - m)!`，完整状态空间树节点数为 `Σ_{k=0..m} P(n, k)`。

- `expandedNodes`（已访问节点）：DFS 进入递归函数 `dfs()` 的节点数（根节点计入 1 次）；A* 从优先队列出队的节点数（目标节点出队也计入）。
- `prunedBranches`（剪枝分支）：DFS 中枚举候选人员后被上界或下界条件直接剪掉、不进入递归的候选分支数；A* 不使用剪枝，恒为 0。
- `generatedNodes`（累计生成/评估节点）：DFS 中进入递归的节点与剪枝分支之和，即 `generatedNodes = expandedNodes + prunedBranches`；A* 中入队节点总数（根节点计 1 次，每生成一个子节点加 1）。

官方 `4×3` 样例（最优总费用 9，任务 1/2/3 分别由人员 2/1/3 承担）：

| 策略 | expandedNodes | prunedBranches | generatedNodes | 说明 |
| --- | --- | --- | --- | --- |
| `naive` | 41 | 0 | 41 | 完整状态空间树 `1 + 4 + 12 + 24` |
| `prune` | 13 | 14 | 27 | 上界剪枝 |
| `bnb`（默认） | 9 | 8 | 17 | 动态列最小下界剪枝 |
| `astar` | 4 | 0 | 10 | 出队 4 个节点，生成 10 个节点 |

## 4. 四种策略的时间与空间开销

设 `V` 为搜索树节点数（最坏 `O(P(n, m))`），`G` 为 A* 生成节点数。

- **朴素 DFS（`naive`）**：每个节点对至多 `n` 个未用人员逐一枚举，候选处理与叶节点方案复制为 `O(m)` 量级；最坏时间 `O(m · P(n, m))`，空间为递归栈 `O(m)` 加 `usedPerson` 与 `currentAssign`，即 `O(n + m)`。
- **上界剪枝 DFS（`prune`）**：在朴素 DFS 基础上，找到首个可行解后若 `nextCost >= minCost` 则剪枝；最坏时间与朴素 DFS 同阶 `O(m · P(n, m))`，实际节点数通常明显下降；不保存额外表，空间仍为 `O(n + m)`。
- **分支限界 DFS（`bnb`）**：每个候选人员在进入递归前计算剩余各列在未用人员上的最小费用和作为下界，单次计算 `O((m - task - 1) · n)`；最坏时间 `O(n · m · P(n, m))`，实际因下界剪枝大幅减少展开节点；空间仍为 `O(n + m)`。
- **Best-First / A*（`astar`）**：节点按 `f = g + h` 最小堆出队，`h` 为与分支限界相同的剩余列最小下界，目标节点首次出队即最优；时间取决于出队/生成节点数与堆操作，可写为 `O(G · (n · m + log G))`（每生成子节点计算下界，另加堆调整），最坏为指数级；空间由 frontier 决定，每个节点保存 `O(m)` 分配路径与 `O(n)` 人员占用标记，最坏 `O(G · (n + m))`，以空间换搜索顺序。

## 5. 搜索面板（`B5/ui/search_panel.hpp/.cpp`）

- `class SearchPanel final : public QWidget`，对象名 `b5SearchPanel`，复用 `ui/page_style.hpp` 的统一样式。
- 公开接口：
  - `reset()`：清空事件、路径、统计与播放状态，状态提示回到“等待求解。”；
  - `setMode(SolveMode)`：显示策略名称；
  - `setRunning(bool)`：求解期间禁用播放控件、启用“取消求解”；结束后恢复；
  - `setStatistics(const AssignmentResult&)`：按结果状态显示完成/取消/输入无效提示，保存并显示最终统计（三项节点统计、最优费用与事件截断提示）；
  - `setEvents(events, truncated)`：载入事件并只把回放进度归零，供“播放/暂停/继续/单步”逐步回放；**已由 `setStatistics()` 保存的最终统计不会被清空**；
  - `appendEvent(event)`：求解过程中实时追加一条事件，刷新路径表、统计与事件日志（会先暂停回放）。
- 最终统计与回放进度分开保存：回放第 0 步及回放结束时显示最终统计；回放进行中按当前步显示事件统计；`appendEvent()` 实时追加时始终显示当前事件统计；`reset()` 才清空最终统计。
- 信号 `cancelRequested()`：用户点击“取消求解”时发出，面板自身不直接操作求解器，由成员 3 的主窗口转发为取消标志。
- 控件 objectName（供集成与测试）：`searchStatus`、`currentCost`、`bestCost`、`visitedNodes`、`generatedNodes`、`prunedNodes`、`currentPath`、`eventLog`、`playButton`、`pauseButton`、`stepButton`、`cancelButton`。
- 展示内容：状态与费用汇总、已访问节点/累计生成/剪枝分支、当前分配路径表（任务 -> 人员，未选择显示“未选择”）、事件日志（选人、回溯、发现更优方案、剪枝原因与下界/上界数据）、播放（350 ms/步）、暂停、继续、单步、取消求解。
- 大规模输入建议：主窗口关闭事件缓存（`recordEvents = false`）或设置较小的 `maxEvents`，只向面板推送统计汇总；需要回放时再对官方/小规模样例打开 `recordEvents`。面板事件日志使用 `QPlainTextEdit` 的 `setMaximumBlockCount(2000)` 限制内存。

## 6. 两套界面如何接入搜索事件

1. **启动**。成员 3 的[独立版主窗口](../ui/main_window.cpp#L193-L243)或 [Studio 控制器](../../studio/src/b5_controller.cpp#L486-L530)把矩阵快照和策略交给后台线程。单次求解开启事件记录，独立版最多缓存 1024 条，Studio 最多缓存 2048 条。
2. **取消**。独立版搜索面板发出 `cancelRequested`，由主窗口设置原子标志。Studio 求解时显示的[「取消」按钮](../../studio/qml/B5View.qml#L133-L139)调用 [`cancelSolve`](../../studio/src/b5_controller.cpp#L532)。成员 2 定义 `shouldCancel` 回调，成员 4 的搜索循环在检查点读取它。暂停回放不会发出取消请求。
3. **返回**。两套界面都在求解结束后把结果送回界面线程。[独立版](../ui/main_window.cpp#L300-L340)先调用 `setStatistics`，有事件时再调用 `setEvents`。可选的 `onEvent` 回调在求解线程同步运行，不能直接修改界面。
4. **回放**。Studio 的 [`finishSolve`](../../studio/src/b5_controller.cpp#L542-L593)先定位到已缓存的最后一步。[`updateReplayProjection`](../../studio/src/b5_controller.cpp#L668)根据当前步刷新计数和日志，[`B5TreeCanvas`](../../studio/src/b5_tree_canvas.cpp#L137)负责把路径画成树。上文 `SearchPanel` 的第 0 步显示规则仅适用于独立版，Studio 归零后显示起始计数。

## 7. 测试与验收

- 纯 C++ 回归：`B5/tests/test_member2_solver_control.cpp`（CMake 目标 `test_member2_solver_control`，CTest 名 `B5Member2SolverControlTests`）覆盖：默认调用不改四策略统计；开启事件后最优费用与统计不变；事件路径与计数口径；事件上限、截断与回调顺序；仅回调模式；启动前取消与搜索中取消、取消后重新求解；重复运行一致；无效矩阵返回 `InvalidInput`。
- Qt 回归：`B5/tests/test_member2_search_panel.cpp`（CMake 目标 `test_member2_search_panel`，CTest 名 `B5SearchPanelTests`，`QT_QPA_PLATFORM=offscreen`）覆盖：初始状态、逐步播放、路径与统计刷新、暂停/继续、播放完成后的按钮状态、事件截断提示、取消信号、统计汇总、重置与实时追加事件，以及“先 `setStatistics()` 再 `setEvents()`”时最终统计不被清空、回放结束后恢复最终统计的回归用例。
- 本地命令：
  ```bash
  python -X utf8 tools/gates/style_gate.py --repo-hygiene
  python -X utf8 -m unittest tools/gates/test_style_gate.py -v
  python -X utf8 tools/ci/run_cpp_checks.py --mode standalone
  python -X utf8 tools/ci/run_cpp_checks.py --mode qt-cmake
  ```
- 验收对照：原有四种策略单测继续通过；分支限界演示至少剪掉一个分支（测试断言存在 `LowerBound` 剪枝事件）；开关事件记录不改变最优费用；取消后可重新求解。
