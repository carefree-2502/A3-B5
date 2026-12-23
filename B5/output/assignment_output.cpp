// 从任务编号查到所选人员，再按行列取单项费用。负责把搜索结果译成可读的分配表。

#include "output/assignment_output.hpp"

#include "solver/assignment_solver.hpp"

#include <iomanip>
#include <string>

namespace b5 {

void printCostMatrix(std::ostream& out, const CostMatrix& cost) {
    out << "费用矩阵（人数 n = " << cost.rows() << "，任务数 m = " << cost.cols()
        << "，底层一维向量长度 = " << cost.size() << "）：\n";
    out << std::setw(8) << " ";
    for (std::size_t task = 0; task < cost.cols(); ++task) {
        out << std::setw(8) << ("T" + std::to_string(task + 1));
    }
    out << '\n';

    for (std::size_t person = 0; person < cost.rows(); ++person) {
        out << std::setw(8) << ("P" + std::to_string(person + 1));
        for (std::size_t task = 0; task < cost.cols(); ++task) {
            out << std::setw(8) << cost.at(person, task);
        }
        out << '\n';
    }
}

void printAssignmentResult(std::ostream& out,
                           const CostMatrix& cost,
                           const AssignmentResult& result,
                           bool showStats) {
    if (!result.feasible) {
        out << "未找到可行的任务分配方案（请确认 n >= m > 0 且费用均为非负整数）。\n";
        return;
    }

    out << "最佳任务分配方案（策略：" << solveModeName(result.mode) << "）：\n";
    for (std::size_t task = 0; task < result.taskToPerson.size(); ++task) {
        const std::size_t person = result.taskToPerson[task];
        out << "  任务 " << (task + 1) << " -> 人员 " << (person + 1) << "（费用："
            << cost.at(person, task) << "）\n";
    }
    out << "最小总费用：" << result.minCost << '\n';

    if (showStats) {
        if (result.mode == SolveMode::BestFirstAStar) {
            out << "搜索统计：出队扩展节点 = " << result.expandedNodes
                << "，累计生成节点 = " << result.generatedNodes << '\n';
        } else {
            out << "搜索统计：进入节点 = " << result.expandedNodes
                << "，剪枝拦截 = " << result.prunedBranches
                << "，评估总节点 = " << result.generatedNodes << '\n';
        }
    }
}

void printModeComparison(std::ostream& out,
                         const CostMatrix& cost,
                         const std::vector<AssignmentResult>& results) {
    if (results.empty()) {
        return;
    }

    printAssignmentResult(out, cost, results.front(), false);
    if (!results.front().feasible) {
        return;
    }

    const std::ios_base::fmtflags savedFlags = out.flags();
    out << "\n不同搜索策略状态空间树规模对比：\n";
    out << "  策略标识 | 最小总费用 | 展开/出队 | 剪枝数 | 评估/生成总节点 | 说明\n";
    out << "  ---------+------------+-----------+--------+-----------------+------------------------\n";
    for (const auto& item : results) {
        out << "  " << std::left << std::setw(8) << solveModeCliName(item.mode) << " | "
            << std::right << std::setw(10) << item.minCost << " | " << std::setw(9)
            << item.expandedNodes << " | " << std::setw(6) << item.prunedBranches << " | "
            << std::setw(15) << item.generatedNodes << " | " << solveModeName(item.mode) << '\n';
    }
    out.flags(savedFlags);
}

} // namespace b5
