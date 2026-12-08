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

// 求解结果：保存每项任务对应的 0-based 人员下标、最小总费用以及搜索统计指标。
struct AssignmentResult {
    bool feasible = false;
    SolveMode mode = SolveMode::BranchAndBoundDfs;
    long long minCost = 0;
    std::vector<std::size_t> taskToPerson;
    std::size_t expandedNodes = 0;  // DFS 进入递归的节点数，或 A* 从优先队列弹出的节点数
    std::size_t prunedBranches = 0; // DFS 阶段被上界或下界直接剪掉的子树分支数
    std::size_t generatedNodes = 0; // 搜索过程中累计生成/评估的状态树节点总数（含根节点）
};

} // namespace b5
