// 给求解器注入取消条件和事件上限。分别检查搜索被停止和只停止记录这两种结果。

#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"
#include "solver/assignment_solver.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {

void require(bool condition, const char* description) {
    if (!condition) {
        throw std::runtime_error(description);
    }
}

b5::CostMatrix makeSampleMatrix() {
    b5::CostMatrix cost(4, 3);
    const int data[12] = {9, 2, 7, 6, 4, 3, 5, 1, 1, 8, 7, 6};
    for (std::size_t person = 0; person < cost.rows(); ++person) {
        for (std::size_t task = 0; task < cost.cols(); ++task) {
            cost.at(person, task) = data[person * cost.cols() + task];
        }
    }
    return cost;
}

std::size_t countEvents(const b5::AssignmentResult& result, b5::SearchEventKind kind) {
    std::size_t count = 0;
    for (const auto& event : result.events) {
        if (event.kind == kind) {
            ++count;
        }
    }
    return count;
}

// 原两参调用保持四种策略的统计与最优费用不变，且不缓存事件。
void checkDefaultCallUnchanged() {
    const b5::CostMatrix cost = makeSampleMatrix();
    const b5::AssignmentResult naive = b5::solveAssignment(cost, b5::SolveMode::NaiveDfs);
    require(naive.status == b5::SolveStatus::Completed && naive.feasible, "朴素 DFS 应正常完成");
    require(naive.minCost == 9, "朴素 DFS 最小费用应为 9");
    require(naive.expandedNodes == 41 && naive.prunedBranches == 0 &&
                naive.generatedNodes == 41,
            "朴素 DFS 统计不应改变");
    require(naive.taskToPerson.size() == 3 && naive.taskToPerson[0] == 1 &&
                naive.taskToPerson[1] == 0 && naive.taskToPerson[2] == 2,
            "固定样例分配方案应为 2/1/3");
    require(naive.events.empty() && naive.totalEvents == 0 && !naive.eventsTruncated,
            "默认调用不应缓存事件");

    const b5::AssignmentResult prune = b5::solveAssignment(cost, b5::SolveMode::CostPrunedDfs);
    require(prune.minCost == 9 && prune.expandedNodes == 13 && prune.prunedBranches == 14 &&
                prune.generatedNodes == 27,
            "上界剪枝 DFS 统计不应改变");

    const b5::AssignmentResult bnb = b5::solveAssignment(cost, b5::SolveMode::BranchAndBoundDfs);
    require(bnb.minCost == 9 && bnb.expandedNodes == 9 && bnb.prunedBranches == 8 &&
                bnb.generatedNodes == 17,
            "分支限界 DFS 统计不应改变");

    const b5::AssignmentResult astar = b5::solveAssignment(cost, b5::SolveMode::BestFirstAStar);
    require(astar.minCost == 9 && astar.expandedNodes == 4 && astar.prunedBranches == 0 &&
                astar.generatedNodes == 10,
            "A* 统计不应改变");
}

// 开启事件记录后最优费用与搜索统计不变，并检查事件路径与统计口径一致。
void checkEventsAndPath() {
    const b5::CostMatrix cost = makeSampleMatrix();
    const b5::SolveMode modes[] = {
        b5::SolveMode::NaiveDfs,
        b5::SolveMode::CostPrunedDfs,
        b5::SolveMode::BranchAndBoundDfs,
        b5::SolveMode::BestFirstAStar,
    };
    for (b5::SolveMode mode : modes) {
        const b5::AssignmentResult baseline = b5::solveAssignment(cost, mode);
        b5::SolveOptions options;
        options.recordEvents = true;
        options.maxEvents = 0;
        const b5::AssignmentResult result = b5::solveAssignment(cost, mode, options);
        require(result.status == b5::SolveStatus::Completed && result.feasible,
                "开启事件记录后应正常完成");
        require(result.minCost == baseline.minCost, "开启事件记录不应改变最优费用");
        require(result.expandedNodes == baseline.expandedNodes &&
                    result.prunedBranches == baseline.prunedBranches &&
                    result.generatedNodes == baseline.generatedNodes,
                "开启事件记录不应改变搜索统计");
        require(!result.eventsTruncated && result.totalEvents == result.events.size(),
                "不限制条数时事件总数应等于缓存条数");
        require(!result.events.empty(), "开启事件记录后应产生事件");

        for (const auto& event : result.events) {
            require(event.path.size() == event.depth, "事件路径长度应等于深度");
            require(event.mode == mode, "事件策略应与求解策略一致");
            if (event.kind == b5::SearchEventKind::EnterNode) {
                require(event.task == event.depth, "进入节点事件的任务下标应等于深度");
            } else if (event.kind == b5::SearchEventKind::Backtrack) {
                require(event.task == event.depth, "回溯事件的任务下标应等于撤销后的深度");
            } else if (event.kind == b5::SearchEventKind::ChoosePerson ||
                       event.kind == b5::SearchEventKind::Prune) {
                require(event.depth == event.task + 1, "选人与剪枝事件的深度应为任务下标加一");
                require(event.path.size() > event.task && event.path[event.task] == event.person,
                        "选人与剪枝事件的路径应包含候选人员");
            } else if (event.kind == b5::SearchEventKind::NewBest) {
                require(event.hasBest && event.bestCost == event.currentCost,
                        "发现更优方案事件应携带当前最优费用");
            }
        }
        require(countEvents(result, b5::SearchEventKind::EnterNode) == result.expandedNodes,
                "进入节点事件数应等于已访问节点数");
        require(countEvents(result, b5::SearchEventKind::Prune) == result.prunedBranches,
                "剪枝事件数应等于剪枝分支数");
        require(countEvents(result, b5::SearchEventKind::NewBest) >= 1,
                "应至少记录一次更优方案");
        if (mode == b5::SolveMode::BestFirstAStar) {
            require(countEvents(result, b5::SearchEventKind::ChoosePerson) ==
                        result.generatedNodes - 1,
                    "A* 选人事件数应等于除根节点外的生成节点数");
            require(countEvents(result, b5::SearchEventKind::Backtrack) == 0,
                    "A* 不应产生回溯事件");
        } else {
            require(countEvents(result, b5::SearchEventKind::ChoosePerson) ==
                            countEvents(result, b5::SearchEventKind::Backtrack) &&
                        countEvents(result, b5::SearchEventKind::ChoosePerson) ==
                            result.expandedNodes - 1,
                    "DFS 选人与回溯事件应一一配对");
        }
        if (mode == b5::SolveMode::CostPrunedDfs) {
            require(countEvents(result, b5::SearchEventKind::Prune) > 0,
                    "上界剪枝策略应产生剪枝事件");
            for (const auto& event : result.events) {
                if (event.kind == b5::SearchEventKind::Prune) {
                    require(event.pruneReason == b5::PruneReason::UpperBound,
                            "上界剪枝策略的剪枝原因应为上界");
                }
            }
        }
        if (mode == b5::SolveMode::BranchAndBoundDfs) {
            require(countEvents(result, b5::SearchEventKind::Prune) > 0,
                    "分支限界策略应产生剪枝事件");
            bool sawLowerBound = false;
            for (const auto& event : result.events) {
                if (event.kind == b5::SearchEventKind::Prune &&
                    event.pruneReason == b5::PruneReason::LowerBound) {
                    sawLowerBound = true;
                    require(event.hasBest, "下界剪枝事件应携带当前最优费用");
                    require(event.lowerBound >= 0, "下界不应为负");
                }
            }
            require(sawLowerBound, "分支限界策略应产生下界剪枝事件");
        }
    }
}

// 缓存上限与关闭缓存时的回调行为；回调顺序应与缓存顺序一致。
void checkCacheLimitAndCallback() {
    const b5::CostMatrix cost = makeSampleMatrix();
    const b5::AssignmentResult baseline = b5::solveAssignment(cost, b5::SolveMode::NaiveDfs);

    std::vector<b5::SearchEvent> callbackEvents;
    b5::SolveOptions options;
    options.recordEvents = true;
    options.maxEvents = 0;
    options.onEvent = [&callbackEvents](const b5::SearchEvent& event) {
        callbackEvents.push_back(event);
    };
    const b5::AssignmentResult full = b5::solveAssignment(cost, b5::SolveMode::NaiveDfs, options);
    require(callbackEvents.size() == full.events.size(),
            "回调条数应与缓存条数一致");
    for (std::size_t i = 0; i < full.events.size(); ++i) {
        require(callbackEvents[i].kind == full.events[i].kind &&
                    callbackEvents[i].currentCost == full.events[i].currentCost &&
                    callbackEvents[i].path == full.events[i].path,
                "回调事件应与缓存事件顺序一致");
    }

    std::size_t callbackCount = 0;
    b5::SolveOptions limited;
    limited.recordEvents = true;
    limited.maxEvents = 3;
    limited.onEvent = [&callbackCount](const b5::SearchEvent&) { ++callbackCount; };
    const b5::AssignmentResult capped = b5::solveAssignment(cost, b5::SolveMode::NaiveDfs, limited);
    require(capped.events.size() == 3, "事件缓存应遵守上限");
    require(capped.eventsTruncated, "超出上限应标记截断");
    require(callbackCount == 3, "超出上限后不应继续回调");
    require(capped.totalEvents > 3, "事件总数应记录全部产生的事件");
    require(capped.status == b5::SolveStatus::Completed && capped.feasible &&
                capped.minCost == 9 && capped.expandedNodes == baseline.expandedNodes,
            "截断事件不应影响求解结果");

    callbackCount = 0;
    b5::SolveOptions callbackOnly;
    callbackOnly.recordEvents = false;
    callbackOnly.maxEvents = 5;
    callbackOnly.onEvent = [&callbackCount](const b5::SearchEvent&) { ++callbackCount; };
    const b5::AssignmentResult streamed =
        b5::solveAssignment(cost, b5::SolveMode::NaiveDfs, callbackOnly);
    require(streamed.events.empty(), "关闭事件缓存时不应保存事件");
    require(callbackCount == 5, "仅回调模式应遵守事件上限");
    require(streamed.eventsTruncated, "仅回调模式超出上限也应标记截断");
    require(streamed.minCost == 9 && streamed.status == b5::SolveStatus::Completed,
            "仅回调模式不应影响求解结果");
}

// 取消检查覆盖启动前、搜索中被回调触发两种场景，且取消后可重新求解。
void checkCancelAndRerun() {
    const b5::CostMatrix cost = makeSampleMatrix();
    const b5::SolveMode modes[] = {
        b5::SolveMode::NaiveDfs,
        b5::SolveMode::CostPrunedDfs,
        b5::SolveMode::BranchAndBoundDfs,
        b5::SolveMode::BestFirstAStar,
    };
    for (b5::SolveMode mode : modes) {
        b5::SolveOptions options;
        options.recordEvents = true;
        options.maxEvents = 0;
        options.shouldCancel = []() { return true; };
        const b5::AssignmentResult result = b5::solveAssignment(cost, mode, options);
        require(result.status == b5::SolveStatus::Cancelled && !result.feasible,
                "启动前取消应返回取消状态");
        require(result.expandedNodes == 0 && result.events.empty() && result.totalEvents == 0,
                "启动前取消不应展开节点或产生事件");
    }

    bool cancelFlag = false;
    b5::SolveOptions options;
    options.recordEvents = true;
    options.maxEvents = 0;
    options.onEvent = [&cancelFlag](const b5::SearchEvent& event) {
        if (event.kind == b5::SearchEventKind::NewBest) {
            cancelFlag = true;
        }
    };
    options.shouldCancel = [&cancelFlag]() { return cancelFlag; };
    const b5::AssignmentResult cancelled =
        b5::solveAssignment(cost, b5::SolveMode::NaiveDfs, options);
    require(cancelled.status == b5::SolveStatus::Cancelled && !cancelled.feasible,
            "搜索中取消应返回取消状态且不能标为已验证最优");
    require(cancelled.expandedNodes > 0 && cancelled.expandedNodes < 41,
            "搜索中取消应提前停止，不能遍历完整棵树");

    b5::SolveOptions rerun;
    rerun.recordEvents = true;
    rerun.maxEvents = 0;
    const b5::AssignmentResult again =
        b5::solveAssignment(cost, b5::SolveMode::NaiveDfs, rerun);
    require(again.status == b5::SolveStatus::Completed && again.feasible &&
                again.minCost == 9 && again.expandedNodes == 41,
            "取消后应能重新求解且不受旧运行影响");
    require(cancelled.events.size() == cancelled.totalEvents && !cancelled.eventsTruncated,
            "取消时已产生的事件应完整保留");
    require(!cancelled.events.empty() &&
                cancelled.events.back().kind != b5::SearchEventKind::Backtrack,
            "取消后不应继续追加回溯事件");
}

// 重复运行事件与统计一致；无效输入返回独立状态。
void checkRepeatAndInvalidInput() {
    const b5::CostMatrix cost = makeSampleMatrix();
    b5::SolveOptions options;
    options.recordEvents = true;
    options.maxEvents = 0;
    const b5::AssignmentResult first =
        b5::solveAssignment(cost, b5::SolveMode::BranchAndBoundDfs, options);
    const b5::AssignmentResult second =
        b5::solveAssignment(cost, b5::SolveMode::BranchAndBoundDfs, options);
    require(first.minCost == second.minCost && first.expandedNodes == second.expandedNodes &&
                first.prunedBranches == second.prunedBranches &&
                first.generatedNodes == second.generatedNodes,
            "重复运行应得到相同结果与统计");
    require(first.events.size() == second.events.size(), "重复运行事件条数应一致");
    for (std::size_t i = 0; i < first.events.size(); ++i) {
        require(first.events[i].kind == second.events[i].kind &&
                    first.events[i].path == second.events[i].path,
                "重复运行事件顺序应一致");
    }

    b5::CostMatrix empty;
    b5::CostMatrix fewerPeople(2, 3, 1);
    b5::CostMatrix negative(2, 2, 1);
    negative.at(0, 0) = -1;
    const b5::CostMatrix invalidMatrices[] = {empty, fewerPeople, negative};
    for (const auto& matrix : invalidMatrices) {
        b5::SolveOptions invalidOptions;
        invalidOptions.recordEvents = true;
        const b5::AssignmentResult result =
            b5::solveAssignment(matrix, b5::SolveMode::BranchAndBoundDfs, invalidOptions);
        require(result.status == b5::SolveStatus::InvalidInput && !result.feasible,
                "无效矩阵应返回输入错误状态");
        require(result.events.empty() && result.totalEvents == 0,
                "无效矩阵不应产生搜索事件");
    }
}

} // namespace

int main() {
    try {
        checkDefaultCallUnchanged();
        checkEventsAndPath();
        checkCacheLimitAndCallback();
        checkCancelAndRerun();
        checkRepeatAndInvalidInput();
    } catch (const std::exception& error) {
        std::cerr << "B5 成员 2 控制接口测试失败：" << error.what() << '\n';
        return EXIT_FAILURE;
    }
    std::cout << "B5 成员 2 求解控制与搜索事件测试全部通过。\n";
    return EXIT_SUCCESS;
}
