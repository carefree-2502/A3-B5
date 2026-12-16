#include "solver/assignment_solver.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>

namespace b5 {

namespace {

// 检查费用矩阵非空、满足 n >= m 且所有费用均为非负整数。
bool isValidCostMatrix(const CostMatrix& cost) {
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

// 关闭事件记录且没有回调时不构造事件，保证旧调用路径的搜索统计与性能不受影响。
bool eventsEnabled(const SolveOptions& options) {
    return options.recordEvents || static_cast<bool>(options.onEvent);
}

// 统一处理事件计数、缓存上限与回调；超过上限的事件只计入总数并标记截断。
void deliverEvent(const SolveOptions& options, AssignmentResult& result, SearchEvent event) {
    ++result.totalEvents;
    const bool withinLimit = options.maxEvents == 0 || result.totalEvents <= options.maxEvents;
    if (!withinLimit) {
        result.eventsTruncated = true;
        return;
    }
    if (options.recordEvents) {
        result.events.push_back(event);
    }
    if (options.onEvent) {
        options.onEvent(event);
    }
}

// 递归执行三种深度优先搜索变体（朴素 DFS、上界剪枝 DFS、动态下界分支限界 DFS）。
AssignmentResult runDfsFamily(const CostMatrix& cost, SolveMode mode,
                              const SolveOptions& options) {
    AssignmentResult result;
    result.mode = mode;

    const std::size_t personCount = cost.rows();
    const std::size_t taskCount = cost.cols();
    std::vector<bool> usedPerson(personCount, false);
    std::vector<std::size_t> currentAssign(taskCount, 0);
    const bool record = eventsEnabled(options);
    bool cancelled = false;

    // 构造一条事件：path 取 currentAssign 中已确定的路径前缀，appendPerson 为 true 时追加候选人员。
    auto emit = [&](SearchEventKind kind, std::size_t task, std::size_t person,
                    long long curCost, long long lowerBound, PruneReason reason,
                    bool appendPerson) {
        if (!record) {
            return;
        }
        SearchEvent event;
        event.kind = kind;
        event.mode = mode;
        event.task = task;
        event.person = person;
        event.depth = task + (appendPerson ? 1U : 0U);
        event.currentCost = curCost;
        event.lowerBound = lowerBound;
        event.bestCost = result.minCost;
        event.hasBest = result.feasible;
        event.pruneReason = reason;
        event.expandedNodes = result.expandedNodes;
        event.generatedNodes = result.generatedNodes;
        event.prunedBranches = result.prunedBranches;
        event.path.reserve(event.depth);
        for (std::size_t i = 0; i < task && i < currentAssign.size(); ++i) {
            event.path.push_back(currentAssign[i]);
        }
        if (appendPerson && task < currentAssign.size()) {
            event.path.push_back(person);
        }
        deliverEvent(options, result, std::move(event));
    };

    std::function<void(std::size_t, long long)> dfs = [&](std::size_t task, long long curCost) {
        if (cancelled) {
            return;
        }
        if (options.shouldCancel && options.shouldCancel()) {
            cancelled = true;
            return;
        }
        ++result.expandedNodes;
        ++result.generatedNodes;

        const long long entryBound =
            record && mode == SolveMode::BranchAndBoundDfs
                ? computeAvailableColumnLowerBound(cost, task, usedPerson)
                : 0;
        emit(SearchEventKind::EnterNode, task, 0, curCost, entryBound, PruneReason::None, false);

        if (task == taskCount) {
            if (!result.feasible || curCost < result.minCost) {
                result.feasible = true;
                result.minCost = curCost;
                result.taskToPerson = currentAssign;
                emit(SearchEventKind::NewBest, task, 0, curCost, 0, PruneReason::None, false);
            }
            return;
        }

        for (std::size_t person = 0; person < personCount; ++person) {
            if (cancelled) {
                return;
            }
            if (options.shouldCancel && options.shouldCancel()) {
                cancelled = true;
                return;
            }
            if (usedPerson[person]) {
                continue;
            }
            const long long nextCost = curCost + static_cast<long long>(cost.at(person, task));

            if (mode == SolveMode::CostPrunedDfs) {
                if (result.feasible && nextCost >= result.minCost) {
                    ++result.prunedBranches;
                    ++result.generatedNodes;
                    emit(SearchEventKind::Prune, task, person, nextCost, 0,
                         PruneReason::UpperBound, true);
                    continue;
                }
            }

            usedPerson[person] = true;
            long long childBound = 0;
            if (mode == SolveMode::BranchAndBoundDfs) {
                childBound = computeAvailableColumnLowerBound(cost, task + 1, usedPerson);
                if (result.feasible && nextCost + childBound >= result.minCost) {
                    ++result.prunedBranches;
                    ++result.generatedNodes;
                    emit(SearchEventKind::Prune, task, person, nextCost, childBound,
                         PruneReason::LowerBound, true);
                    usedPerson[person] = false;
                    continue;
                }
            }

            currentAssign[task] = person;
            emit(SearchEventKind::ChoosePerson, task, person, nextCost, childBound,
                 PruneReason::None, true);
            dfs(task + 1, nextCost);
            usedPerson[person] = false;
            if (cancelled) {
                return;
            }
            // 回调可能在子树内请求取消：在追加回溯事件前再确认一次，避免取消后继续产生事件。
            if (options.shouldCancel && options.shouldCancel()) {
                cancelled = true;
                return;
            }
            emit(SearchEventKind::Backtrack, task, person, curCost, 0,
                 PruneReason::None, false);
        }
    };

    dfs(0, 0);
    if (cancelled) {
        result.status = SolveStatus::Cancelled;
        // 取消时不能把此前找到的最好方案继续标为已验证最优。
        result.feasible = false;
    } else {
        result.status = SolveStatus::Completed;
    }
    return result;
}

// 最佳优先分支限界（A*）：按 f = g + h_avail 从最小堆弹出节点，首次弹出完整分配即全局最优。
AssignmentResult runBestFirstAStar(const CostMatrix& cost, const SolveOptions& options) {
    struct SearchNode {
        long long f = 0;
        std::size_t seq = 0;
        long long g = 0;
        std::vector<std::size_t> assign;
        std::vector<bool> usedPerson;

        // 优先队列默认最大堆，此处配合 std::greater 实现按 f 升序、同 f 按入队序号升序弹出。
        bool operator>(const SearchNode& other) const noexcept {
            if (f != other.f) {
                return f > other.f;
            }
            return seq > other.seq;
        }
    };

    AssignmentResult result;
    result.mode = SolveMode::BestFirstAStar;

    const std::size_t personCount = cost.rows();
    const std::size_t taskCount = cost.cols();
    const bool record = eventsEnabled(options);
    bool cancelled = false;

    auto emit = [&](SearchEventKind kind, std::size_t task, std::size_t person,
                    const std::vector<std::size_t>& path, long long g, long long h) {
        if (!record) {
            return;
        }
        SearchEvent event;
        event.kind = kind;
        event.mode = SolveMode::BestFirstAStar;
        event.task = task;
        event.person = person;
        event.depth = path.size();
        event.currentCost = g;
        event.lowerBound = h;
        event.bestCost = result.minCost;
        event.hasBest = result.feasible;
        event.pruneReason = PruneReason::None;
        event.expandedNodes = result.expandedNodes;
        event.generatedNodes = result.generatedNodes;
        event.prunedBranches = result.prunedBranches;
        event.path = path;
        deliverEvent(options, result, std::move(event));
    };

    std::priority_queue<SearchNode, std::vector<SearchNode>, std::greater<SearchNode>> frontier;
    std::vector<bool> initUsed(personCount, false);
    const long long rootBound = computeAvailableColumnLowerBound(cost, 0, initUsed);

    std::size_t nextSeq = 0;
    frontier.push(SearchNode{rootBound, nextSeq++, 0, {}, std::move(initUsed)});
    result.generatedNodes = 1;

    while (!frontier.empty()) {
        if (options.shouldCancel && options.shouldCancel()) {
            cancelled = true;
            break;
        }
        SearchNode current = frontier.top();
        frontier.pop();
        ++result.expandedNodes;

        const std::size_t task = current.assign.size();
        emit(SearchEventKind::EnterNode, task, 0, current.assign, current.g,
             current.f - current.g);

        if (task == taskCount) {
            result.feasible = true;
            result.minCost = current.g;
            result.taskToPerson = std::move(current.assign);
            emit(SearchEventKind::NewBest, taskCount, 0, result.taskToPerson, current.g, 0);
            result.status = SolveStatus::Completed;
            return result;
        }

        for (std::size_t person = 0; person < personCount; ++person) {
            if (options.shouldCancel && options.shouldCancel()) {
                cancelled = true;
                break;
            }
            if (current.usedPerson[person]) {
                continue;
            }
            SearchNode child;
            child.usedPerson = current.usedPerson;
            child.usedPerson[person] = true;
            child.assign = current.assign;
            child.assign.push_back(person);
            child.g = current.g + static_cast<long long>(cost.at(person, task));
            const long long childBound =
                computeAvailableColumnLowerBound(cost, task + 1, child.usedPerson);
            child.f = child.g + childBound;
            child.seq = nextSeq++;

            ++result.generatedNodes;
            emit(SearchEventKind::ChoosePerson, task, person, child.assign, child.g,
                 childBound);
            frontier.push(std::move(child));
        }
        if (cancelled) {
            break;
        }
    }

    if (cancelled) {
        result.status = SolveStatus::Cancelled;
        result.feasible = false;
    } else {
        result.status = SolveStatus::Completed;
    }
    return result;
}

} // namespace

const char* solveModeName(SolveMode mode) noexcept {
    switch (mode) {
        case SolveMode::NaiveDfs:
            return "朴素 DFS（完整状态空间树）";
        case SolveMode::CostPrunedDfs:
            return "上界剪枝 DFS";
        case SolveMode::BranchAndBoundDfs:
            return "DFS 分支限界（动态列最小下界）";
        case SolveMode::BestFirstAStar:
            return "Best-First 分支限界（A*）";
    }
    return "未知策略";
}

const char* solveModeCliName(SolveMode mode) noexcept {
    switch (mode) {
        case SolveMode::NaiveDfs:
            return "naive";
        case SolveMode::CostPrunedDfs:
            return "prune";
        case SolveMode::BranchAndBoundDfs:
            return "bnb";
        case SolveMode::BestFirstAStar:
            return "astar";
    }
    return "bnb";
}

bool parseSolveMode(const std::string& text, SolveMode& outMode) {
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });

    if (lower == "naive" || lower == "dfs") {
        outMode = SolveMode::NaiveDfs;
        return true;
    }
    if (lower == "prune" || lower == "cost-pruned") {
        outMode = SolveMode::CostPrunedDfs;
        return true;
    }
    if (lower == "bnb" || lower == "branch-and-bound") {
        outMode = SolveMode::BranchAndBoundDfs;
        return true;
    }
    if (lower == "astar" || lower == "a*" || lower == "best-first") {
        outMode = SolveMode::BestFirstAStar;
        return true;
    }
    return false;
}

long long computeAvailableColumnLowerBound(const CostMatrix& cost,
                                           std::size_t startTask,
                                           const std::vector<bool>& usedPerson) {
    if (usedPerson.size() != cost.rows()) {
        throw std::invalid_argument("usedPerson 长度必须等于费用矩阵行数");
    }
    long long lowerBound = 0;
    for (std::size_t task = startTask; task < cost.cols(); ++task) {
        int columnMin = std::numeric_limits<int>::max();
        bool foundAvailable = false;
        for (std::size_t person = 0; person < cost.rows(); ++person) {
            if (!usedPerson[person]) {
                const int cell = cost.at(person, task);
                if (!foundAvailable || cell < columnMin) {
                    columnMin = cell;
                    foundAvailable = true;
                }
            }
        }
        if (foundAvailable) {
            lowerBound += static_cast<long long>(columnMin);
        }
    }
    return lowerBound;
}

AssignmentResult solveAssignment(const CostMatrix& cost, SolveMode mode,
                                 const SolveOptions& options) {
    AssignmentResult invalid;
    invalid.mode = mode;
    invalid.status = SolveStatus::InvalidInput;
    if (!isValidCostMatrix(cost)) {
        return invalid;
    }
    if (mode == SolveMode::BestFirstAStar) {
        return runBestFirstAStar(cost, options);
    }
    return runDfsFamily(cost, mode, options);
}

AssignmentResult solveAssignment(const CostMatrix& cost, SolveMode mode) {
    return solveAssignment(cost, mode, SolveOptions{});
}

} // namespace b5
