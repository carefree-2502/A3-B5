// 对比时把同一张矩阵交给四种策略。计时、验算分开，避免把界面刷新或核对答案的开销算给算法。

#include "performance.hpp"

#include "solver/assignment_solver.hpp"

#include <algorithm>
#include <chrono>

namespace b5 {
namespace {

// 中位数：排序后取中间值；偶数个取中间两个的平均。
// 先把同一策略的多次耗时排序。奇数次取中间一项，偶数次取中间两项的平均数。
// 偶尔一次系统调度变慢，对中间位置的影响通常比对算术平均数小。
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

// 跳过搜索过程，只用矩阵和候选方案重新算一遍。它能检查方案合法、费用相符，无法单独证明全局最优。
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
    // 每列按任务读一次选中的行号。先查越界，再看这人是否用过，最后从原矩阵重新加费用。
    // 这些检查能排除重复用人和算错总价，不能单独排除另一份更便宜的合法方案。
    for (std::size_t task = 0; task < cost.cols(); ++task) {
        const std::size_t person = result.taskToPerson[task];
        if (person >= cost.rows()) {
            errorMessage = "方案包含越界的人员编号";
            return false;
        }
        // 任务按列遍历，列数已经核对。再检查行号范围和人员是否重复，就能验证每列恰好一人、每人最多一次。
        if (used[person]) {
            errorMessage = "同一人员被分配了多个任务";
            return false;
        }
        used[person] = true;
        total += static_cast<long long>(cost.at(person, task));
    }
    // 即便人选完全合法，求解器也可能报错总价。必须从原矩阵累加，不能直接信任输出字段。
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
            const bool hasTimeout = options.timeoutMilliseconds > 0.0;
            const auto timeoutDuration =
                std::chrono::duration<double, std::milli>(options.timeoutMilliseconds);

            // 每次重新求解同一快照，计时不包括读文件和绘图。记录多次耗时，降低单次调度抖动的影响。
            for (int run = 0; run < repetitions; ++run) {
                if (cancelRequested && cancelRequested()) {
                    cancelled = true;
                    break;
                }

                // 关闭事件记录保持低开销，同时通过受控入口在节点粒度响应取消与单次超时。
                // 比较时关掉事件记录，避免给会产生更多回放动作的策略额外计入大量复制成本。
                // 每次回调都可以响应取消，但每 1024 次检查才读取一次时钟，控制测时本身带来的开销。
                SolveOptions solveOptions;
                solveOptions.recordEvents = false;
                const auto start = std::chrono::steady_clock::now();
                std::size_t checkCounter = 0;
                if (cancelRequested || hasTimeout) {
                    solveOptions.shouldCancel = [&]() {
                        if (cancelRequested && cancelRequested()) {
                            cancelled = true;
                            return true;
                        }
                        // 按批次采样时钟，避免每次节点检查频繁读取时钟而扭曲中位数耗时。
                        // 取消标志每次回调都检查。读时钟较贵，所以每 1024 次检查才采一次，返回后还要核对实际用时。
                        if (hasTimeout && (++checkCounter & 1023u) == 0u) {
                            const auto elapsed = std::chrono::steady_clock::now() - start;
                            if (elapsed > timeoutDuration) {
                                timedOut = true;
                                return true;
                            }
                        }
                        return false;
                    };
                }

                // 只统计求解调用本身：不含矩阵读取、界面刷新与过程事件展示。
                // 求解返回以后再查一次实际耗时。小树可能在下一次定期检查前就已经跑完了。
                // 被取消或超时的这一轮不加入正常耗时样本，不能把提前停止误报成速度快。
                lastResult = solveAssignment(snapshot, mode, solveOptions);
                const double elapsedMs = std::chrono::duration<double, std::milli>(
                                             std::chrono::steady_clock::now() - start)
                                             .count();
                if (cancelled) {
                    break;
                }
                if (timedOut || (hasTimeout && elapsedMs > options.timeoutMilliseconds)) {
                    timedOut = true;
                    break;
                }
                if (lastResult.status == SolveStatus::Cancelled) {
                    cancelled = true;
                    break;
                }
                // 只有正常结束的一次才进入耗时样本。超时和取消都不是特别快的成功结果。
                durations.push_back(elapsedMs);
            }

            // 耗时排完序取中位数，只用已经完成的几次结果。再把最后一次找到的方案交给独立检查函数。
            // 合法性检查放在计时区间外，不会让某种策略因为多做了核对而显得更慢。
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
    // 只有完成的策略才放进比较集合。看到费用一致时，还得先确认到底完成了几种。
    // 只有一种完成也可能显示费用一致，不能据此声称已经交叉验证了四种算法。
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
        // 方案可能不同而总价相同。发现两种人选才标记并列，没有发现也不能断言解唯一。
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
