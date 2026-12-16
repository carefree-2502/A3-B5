#pragma once

#include "assignment_result.hpp"
#include "cost_matrix.hpp"

#include <cstddef>
#include <functional>
#include <string>

namespace b5 {

// 一次求解任务的最终状态：完成、被取消或出错（含输入矩阵无效等）。
enum class SolveStatus { Completed, Cancelled, Failed };

// 搜索过程事件类型：用于搜索面板解释分支限界、回溯与剪枝的过程。
enum class SolveEventKind {
    EnterNode,  // 进入一个状态空间树节点（为下一项任务选入一名人员）
    Backtrack,  // 从当前状态回退（撤销最近一次选人）
    Prune,      // 剪掉一个候选分支（上界或下界）
    UpdateBest, // 找到一个更优的完整分配方案
};

// 单条搜索过程事件：只带界面解释与统计所需的最小字段。
struct SolveEvent {
    SolveEventKind kind = SolveEventKind::EnterNode;
    SolveMode mode = SolveMode::BranchAndBoundDfs;
    std::size_t depth = 0;        // 已确定人员的任务数：根为 0，全部 m 项完成时为 m
    std::size_t taskIndex = 0;    // 当前进入、回退或剪枝对应的任务下标（0-based）
    int personIndex = -1;         // 涉及的人员下标（0-based）；不适用时为 -1
    long long currentCost = 0;    // 当前部分方案的费用
    long long lowerBound = 0;     // 当前状态的可采纳下界（不含 currentCost；不适用时为 0）
    long long bestCost = 0;       // 目前最优完整方案的费用；hasBest 为 false 时无意义
    bool hasBest = false;         // 是否已经找到完整方案
    bool prunedByLowerBound = false; // 仅 Prune 事件：true 表示下界剪枝，false 表示上界剪枝
    std::size_t expandedNodes = 0;   // 截至该事件已访问（进入或弹出）的状态空间树节点数
    std::size_t prunedBranches = 0;  // 截至该事件已剪掉的分支数
};

// 搜索过程回调：在求解线程内同步调用，回调中不得直接操作界面对象。
using SolveProgressCallback = std::function<void(const SolveEvent&)>;

// 取消检查：返回 true 表示请求取消；求解器应在进入下一个节点前尽快停止。
using SolveCancelCheck = std::function<bool()>;

// 受控求解的选项：各回调都可为空；步长与事件上限用于大规模输入时降低刷新频率。
struct SolveControl {
    SolveProgressCallback onProgress; // 为空时不回调过程事件
    SolveCancelCheck cancelRequested; // 为空时不可取消
    std::size_t progressStride = 1;   // 每累计 N 个状态变化才回调一次；N <= 1 表示逐个回调
    std::size_t eventLimit = 0;       // 事件回调总数上限；0 表示不限制
};

// 求解结果：状态与结果一起返回，取消和出错不能混成“无解”。
struct SolveOutcome {
    SolveStatus status = SolveStatus::Failed;
    AssignmentResult result;  // 仅 status == Completed 时有效
    std::string errorMessage; // status == Failed 时的可显示原因
};

// 受控求解入口：由成员 2 在 solver/assignment_solver.cpp 中实现，声明先在此约定。
// 原有 AssignmentResult solveAssignment(const CostMatrix&, SolveMode) 保持不变，命令行程序继续使用。
SolveOutcome solveAssignment(const CostMatrix& cost, SolveMode mode, const SolveControl& control);

} // namespace b5
