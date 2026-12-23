// 从任务编号查到所选人员，再按行列取单项费用。负责把搜索结果译成可读的分配表。
// 相关接口：printCostMatrix、printAssignmentResult、printModeComparison。

#pragma once

#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"

#include <ostream>
#include <vector>

namespace b5 {

// 以行列对齐表格格式打印费用矩阵（1-based 人员与任务编号）。
void printCostMatrix(std::ostream& out, const CostMatrix& cost);

// 打印单次求解的最佳分配方案与最小总费用，可选附带状态空间树搜索统计信息。
void printAssignmentResult(std::ostream& out,
                           const CostMatrix& cost,
                           const AssignmentResult& result,
                           bool showStats = false);

// 打印多种搜索策略在同一费用矩阵上的最优费用与节点扩展对比表。
void printModeComparison(std::ostream& out,
                         const CostMatrix& cost,
                         const std::vector<AssignmentResult>& results);

} // namespace b5
