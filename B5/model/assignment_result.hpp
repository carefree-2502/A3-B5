// taskToPerson 按任务存人，屏幕编号比数组下标大一。样例内部是 1、0、2，界面显示 2、1、3。
// 先看 status 确认搜索完成，再看费用。取消时即使曾找到方案，也不能断言它最优。

#pragma once

#include <cstddef>
#include <vector>

namespace b5 {

// 状态空间树求解策略：用于默认高效求解，以及对比不同剪枝策略的搜索规模。
enum class SolveMode {
    NaiveDfs,
    CostPrunedDfs,
    BranchAndBoundDfs,
    BestFirstAStar,
};

// 求解结束状态：界面据此区分“求解完成”“用户取消”和“输入错误”。
enum class SolveStatus {
    NotRun,       // 尚未调用求解器，默认结果结构使用该状态
    Completed,    // 搜索正常结束
    Cancelled,    // 搜索被取消检查中断
    InvalidInput, // 费用矩阵不满足 n >= m 或含非法费用
};

// 可解释搜索事件种类：小规模演示按事件顺序还原搜索过程。
enum class SearchEventKind {
    EnterNode,    // 进入一个搜索节点（DFS 递归进入或 A* 出队）
    ChoosePerson, // 为当前任务尝试一名人员并向下搜索
    Backtrack,    // 撤销当前任务的人员选择并回溯
    NewBest,      // 首次找到完整分配或发现更优方案
    Prune,        // 因上界或下界直接剪掉候选分支
};

// 剪枝原因：上界剪枝指候选累计费用已不低于已知最优；下界剪枝还计入了剩余任务下界。
enum class PruneReason {
    None,
    UpperBound,
    LowerBound,
};

// 一次可解释的搜索事件：保存当前费用、下界、剪枝原因、当前分配路径和累计统计。
// path 是从任务 0 开始的任务到人员（0-based）分配前缀，长度与 depth 一致。
// 一次选人和真正进入这个节点是两个动作。同一个候选可能被剪掉，根本不会进入递归。
// 记录当时的费用和计数，才能在回放过去某一步时显示当时已经知道的结果。
struct SearchEvent {
    SearchEventKind kind = SearchEventKind::EnterNode;
    SolveMode mode = SolveMode::BranchAndBoundDfs;
    std::size_t task = 0;          // 事件涉及的任务下标（0-based）
    std::size_t person = 0;        // 事件涉及的人员下标（0-based）；仅选人、回溯、剪枝有效
    std::size_t depth = 0;         // path 的长度，即当前已分配任务数
    long long currentCost = 0;     // 当前累计费用；剪枝事件为候选分支的累计费用
    long long lowerBound = 0;      // 剩余任务下界；没有下界的策略为 0
    long long bestCost = 0;        // 已知最优费用；hasBest 为 false 时无意义
    bool hasBest = false;
    PruneReason pruneReason = PruneReason::None;
    std::vector<std::size_t> path; // 当前分配路径前缀（任务 -> 人员，0-based）
    std::size_t expandedNodes = 0; // 事件发生时累计的已访问节点数
    std::size_t generatedNodes = 0;
    std::size_t prunedBranches = 0;
};

// 求解结果：保存每项任务对应的 0-based 人员下标、最小总费用以及搜索统计指标。
// feasible 仅在求解正常完成且找到完整分配时为 true；取消或输入错误时为 false。
// 取消时 minCost 与 taskToPerson 可能保留取消前找到的当前最好方案，仅用于展示，不代表最优。
struct AssignmentResult {
    bool feasible = false;
    SolveStatus status = SolveStatus::NotRun;
    SolveMode mode = SolveMode::BranchAndBoundDfs;
    long long minCost = 0;
    std::vector<std::size_t> taskToPerson;
    std::size_t expandedNodes = 0;  // DFS 进入递归的节点数，或 A* 从优先队列弹出的节点数
    std::size_t prunedBranches = 0; // DFS 阶段被上界或下界直接剪掉的子树分支数
    std::size_t generatedNodes = 0; // 搜索过程中累计生成/评估的状态树节点总数（含根节点）
    std::size_t totalEvents = 0;    // 求解过程中实际产生的事件总数（可能大于缓存条数）
    bool eventsTruncated = false;   // 事件超出缓存或回调上限被截断时为 true
    std::vector<SearchEvent> events; // 按产生顺序缓存的可解释搜索事件
};

} // namespace b5
