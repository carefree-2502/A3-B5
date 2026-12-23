// 先手算一条路：任务依次交给第 2、1、3 人，费用 6 + 2 + 1 = 9。然后看其他路为什么可以不走完。
// 实现细节见同目录 assignment_solver.cpp。

#pragma once

#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"

#include <cstddef>
#include <functional>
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

// 求解的可选控制参数：关闭事件记录时求解行为与旧实现完全一致。
// 事件按搜索顺序产生；超过 maxEvents 后不再缓存或回调，但搜索继续进行。
// 记录、通知和取消是三件独立的事。关闭缓存后如果仍提供通知函数，求解器还需要构造事件。
// 需要提前停止计算时由检查函数返回真，不能把停止播放当成取消搜索。
struct SolveOptions {
    bool recordEvents = false; // 是否把事件缓存进结果的 events 字段
    std::size_t maxEvents = 1024; // 最多缓存/回调的事件条数；0 表示不限制
    std::function<void(const SearchEvent&)> onEvent; // 每条事件产生时同步回调（在求解线程内执行）
    std::function<bool()> shouldCancel; // 返回 true 时尽快停止搜索并返回取消状态
};

// 按指定搜索策略在状态空间树上求解最小总费用任务分配方案（保留原命令行调用方式）。
AssignmentResult solveAssignment(const CostMatrix& cost,
                                 SolveMode mode = SolveMode::BranchAndBoundDfs);

// 带可选控制的求解重载：支持进度事件、缓存上限与取消检查。
AssignmentResult solveAssignment(const CostMatrix& cost,
                                 SolveMode mode,
                                 const SolveOptions& options);

} // namespace b5
