#include "performance.hpp"

#include "solver/assignment_solver.hpp"

#include <algorithm>
#include <chrono>

namespace b5 {
namespace {

// 中位数：排序后取中间值；偶数个取中间两个的平均。
double medianOf(std::vector<double> values) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const std::size_t count = values.size();
    if (count % 2 == 1) {
        return values[count / 2];
    }
    return (values[count / 2 - 1] + values[count / 2]) / 2.0;
}

// 与求解器相同的输入前提：非空、n >= m、费用均非负。
bool isUsableMatrix(const CostMatrix& cost) {
    if (cost.empty() || cost.rows() < cost.cols()) {
        return false;
    }
    for (int value : cost.rawData()) {
        if (value < 0) {
            return false;
        }
    }
    return true;
}

} // namespace

bool validateAssignment(const CostMatrix& cost, const AssignmentResult& result,
                        std::string& errorMessage) {
    errorMessage.clear();
    if (!isUsableMatrix(cost)) {
        errorMessage = "费用矩阵无效";
        return false;
    }
    if (!result.feasible) {
        errorMessage = "没有找到可行方案";
        return false;
    }
    if (result.taskToPerson.size() != cost.cols()) {
        errorMessage = "方案的任务数量与矩阵不一致";
        return false;
    }

    std::vector<bool> used(cost.rows(), false);
    long long total = 0;
    for (std::size_t task = 0; task < cost.cols(); ++task) {
        const std::size_t person = result.taskToPerson[task];
        if (person >= cost.rows()) {
            errorMessage = "方案包含越界的人员编号";
            return false;
        }
        if (used[person]) {
            errorMessage = "同一人员被分配了多个任务";
            return false;
        }
        used[person] = true;
        total += static_cast<long long>(cost.at(person, task));
    }
    if (total != result.minCost) {
        errorMessage = "方案总费用与记录的最优费用不一致";
        return false;
    }
    return true;
}

PerformanceReport runPerformanceComparison(
    const CostMatrix& snapshot, const PerformanceOptions& options,
    const std::function<bool()>& cancelRequested,
    const std::function<void(const PerformanceRow&)>& onStrategyFinished) {
    PerformanceReport report;
    const int repetitions = std::max(1, options.repetitions);
    const bool usable = isUsableMatrix(snapshot);
    bool cancelled = false;

    for (const SolveMode mode : {SolveMode::NaiveDfs, SolveMode::CostPrunedDfs,
                                 SolveMode::BranchAndBoundDfs, SolveMode::BestFirstAStar}) {
        PerformanceRow row;
        row.mode = mode;

        if (!usable) {
            row.status = PerformanceStatus::Failed;
            row.message = "费用矩阵无效";
        } else if (cancelled || (cancelRequested && cancelRequested())) {
            cancelled = true;
            row.status = PerformanceStatus::Cancelled;
        } else {
            std::vector<double> durations;
            AssignmentResult lastResult;
            bool timedOut = false;
            for (int run = 0; run < repetitions; ++run) {
                if (cancelRequested && cancelRequested()) {
                    cancelled = true;
                    break;
                }
                // 只统计求解调用本身：不含矩阵读取、界面刷新与过程事件展示。
                const auto start = std::chrono::steady_clock::now();
                lastResult = solveAssignment(snapshot, mode);
                const double elapsedMs = std::chrono::duration<double, std::milli>(
                                             std::chrono::steady_clock::now() - start)
                                             .count();
                // 受控求解接口合入前只能在每次求解返回后判定超时，无法中断单次同步求解。
                if (options.timeoutMilliseconds > 0.0 &&
                    elapsedMs > options.timeoutMilliseconds) {
                    timedOut = true;
                    break;
                }
                durations.push_back(elapsedMs);
            }

            row.result = lastResult;
            row.completedRuns = static_cast<int>(durations.size());
            if (!durations.empty()) {
                row.medianMilliseconds = medianOf(durations);
            }
            if (lastResult.feasible) {
                row.planValid = validateAssignment(snapshot, lastResult, row.planMessage);
            }

            if (cancelled) {
                row.status = PerformanceStatus::Cancelled;
            } else if (timedOut) {
                row.status = PerformanceStatus::TimedOut;
                row.message = "单次求解超过时限";
            } else if (!lastResult.feasible) {
                row.status = PerformanceStatus::Failed;
                row.message = "没有找到可行方案";
            } else {
                row.status = PerformanceStatus::Completed;
            }
        }

        report.rows.push_back(row);
        if (onStrategyFinished) {
            onStrategyFinished(row);
        }
    }

    // 汇总：只在完成的策略之间比较最优费用与方案合法性；并列最优按方案是否相同判断。
    std::vector<const PerformanceRow*> completed;
    for (const PerformanceRow& row : report.rows) {
        if (row.status == PerformanceStatus::Completed) {
            completed.push_back(&row);
        }
    }
    report.completedCount = static_cast<int>(completed.size());
    if (!completed.empty()) {
        report.costsAgree = true;
        report.allPlansValid = true;
        report.commonMinCost = completed.front()->result.minCost;
        for (const PerformanceRow* row : completed) {
            report.costsAgree =
                report.costsAgree && row->result.minCost == report.commonMinCost;
            report.allPlansValid = report.allPlansValid && row->planValid;
        }
        if (completed.size() >= 2 && report.costsAgree) {
            const std::vector<std::size_t>& firstPlan = completed.front()->result.taskToPerson;
            for (std::size_t index = 1; index < completed.size(); ++index) {
                if (completed[index]->result.taskToPerson != firstPlan) {
                    report.hasTiedOptimalPlans = true;
                    break;
                }
            }
        }
    }
    return report;
}

} // namespace b5
