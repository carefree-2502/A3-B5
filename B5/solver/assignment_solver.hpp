#pragma once

#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace b5 {

// 返回求解策略的简体中文展示名称。
const char* solveModeName(SolveMode mode) noexcept;

// 返回求解策略的命令行短名称（naive / prune / bnb / astar）。
const char* solveModeCliName(SolveMode mode) noexcept;

// 解析命令行策略名称，成功返回 true 并写入 outMode。
bool parseSolveMode(const std::string& text, SolveMode& outMode);

// 计算剩余任务 [startTask, cols) 在未分配人员集合上的动态列最小可采纳下界。
long long computeAvailableColumnLowerBound(const CostMatrix& cost,
                                           std::size_t startTask,
                                           const std::vector<bool>& usedPerson);

// 按指定搜索策略在状态空间树上求解最小总费用任务分配方案。
AssignmentResult solveAssignment(const CostMatrix& cost,
                                 SolveMode mode = SolveMode::BranchAndBoundDfs);

} // namespace b5
