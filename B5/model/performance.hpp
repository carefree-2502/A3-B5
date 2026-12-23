// 先看 validateAssignment 能证明什么，再看 runPerformanceComparison 如何比较已完成的结果。
// 实现细节见同目录 performance.cpp。

#pragma once

#include "assignment_result.hpp"
#include "cost_matrix.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace b5 {

// 一次性能对比中每个策略的最终状态：完成、超时、取消或失败。
enum class PerformanceStatus { Completed, TimedOut, Cancelled, Failed };

// 单个策略的对比结果：状态、最优方案、节点统计与中位数耗时。
struct PerformanceRow {
    SolveMode mode = SolveMode::BranchAndBoundDfs;
    PerformanceStatus status = PerformanceStatus::Failed;
    AssignmentResult result;  // 最后一次求解结果，用于读取最优费用与节点计数
    bool planValid = false;   // 独立校验：任务数量、人员范围与唯一性、总费用与矩阵一致
    std::string planMessage;  // 方案校验不通过的原因；通过时为空
    std::string message;      // 超时、取消或失败时的说明
    int completedRuns = 0;    // 在时限内完成的重复次数
    double medianMilliseconds = 0.0; // 完成重复的中位数耗时（毫秒）
};

// 对比选项：重复次数与单次求解时限；时限 <= 0 表示不限。
struct PerformanceOptions {
    int repetitions = 5;
    double timeoutMilliseconds = 30000.0;
};

// 四种策略的总报告。
struct PerformanceReport {
    std::vector<PerformanceRow> rows; // 固定四行：naive / prune / bnb / astar
    int completedCount = 0;           // 完成的策略数
    bool costsAgree = false;          // 完成的策略最优费用一致
    long long commonMinCost = 0;      // 一致时的最优费用
    bool allPlansValid = false;       // 完成的策略方案全部通过独立校验
    bool hasTiedOptimalPlans = false; // 多个不同方案得到相同最优费用（并列最优）
};

// 独立校验一个分配方案：任务数量、人员范围与唯一性、总费用等于 result.minCost。
bool validateAssignment(const CostMatrix& cost, const AssignmentResult& result,
                        std::string& errorMessage);

// 用同一份矩阵快照依次运行四种策略并计时。
// - 只统计 solveAssignment 调用本身的耗时，不含矩阵读取、界面刷新与过程展示；
// - 每个策略重复 repetitions 次，取中位数；某次求解超过 timeoutMilliseconds 时该策略记为超时，
//   跳过它剩余的重复，其他策略继续运行；
// - cancelRequested 返回 true 后，当前与后续策略都记为取消；
// - onStrategyFinished 在每个策略结束后于调用线程内回调。
PerformanceReport runPerformanceComparison(
    const CostMatrix& snapshot,
    const PerformanceOptions& options = PerformanceOptions{},
    const std::function<bool()>& cancelRequested = {},
    const std::function<void(const PerformanceRow&)>& onStrategyFinished = {});

} // namespace b5
