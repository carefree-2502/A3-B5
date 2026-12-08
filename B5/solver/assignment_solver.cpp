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

// 递归执行三种深度优先搜索变体（朴素 DFS、上界剪枝 DFS、动态下界分支限界 DFS）。
AssignmentResult runDfsFamily(const CostMatrix& cost, SolveMode mode) {
    AssignmentResult result;
    result.mode = mode;

    const std::size_t personCount = cost.rows();
    const std::size_t taskCount = cost.cols();
    std::vector<bool> usedPerson(personCount, false);
    std::vector<std::size_t> currentAssign(taskCount, 0);

    std::function<void(std::size_t, long long)> dfs = [&](std::size_t task, long long curCost) {
        ++result.expandedNodes;
        ++result.generatedNodes;

        if (task == taskCount) {
            if (!result.feasible || curCost < result.minCost) {
                result.feasible = true;
                result.minCost = curCost;
                result.taskToPerson = currentAssign;
            }
            return;
        }

        for (std::size_t person = 0; person < personCount; ++person) {
            if (usedPerson[person]) {
                continue;
            }
            const long long nextCost = curCost + static_cast<long long>(cost.at(person, task));

            if (mode == SolveMode::CostPrunedDfs) {
                if (result.feasible && nextCost >= result.minCost) {
                    ++result.prunedBranches;
                    ++result.generatedNodes;
                    continue;
                }
            }

            usedPerson[person] = true;
            if (mode == SolveMode::BranchAndBoundDfs) {
                const long long lowerBound =
                    computeAvailableColumnLowerBound(cost, task + 1, usedPerson);
                if (result.feasible && nextCost + lowerBound >= result.minCost) {
                    ++result.prunedBranches;
                    ++result.generatedNodes;
                    usedPerson[person] = false;
                    continue;
                }
            }

            currentAssign[task] = person;
            dfs(task + 1, nextCost);
            usedPerson[person] = false;
        }
    };

    dfs(0, 0);
    return result;
}

// 最佳优先分支限界（A*）：按 f = g + h_avail 从最小堆弹出节点，首次弹出完整分配即全局最优。
AssignmentResult runBestFirstAStar(const CostMatrix& cost) {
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

    std::priority_queue<SearchNode, std::vector<SearchNode>, std::greater<SearchNode>> frontier;
    std::vector<bool> initUsed(personCount, false);
    const long long rootBound = computeAvailableColumnLowerBound(cost, 0, initUsed);

    std::size_t nextSeq = 0;
    frontier.push(SearchNode{rootBound, nextSeq++, 0, {}, std::move(initUsed)});
    result.generatedNodes = 1;

    while (!frontier.empty()) {
        SearchNode current = frontier.top();
        frontier.pop();
        ++result.expandedNodes;

        const std::size_t task = current.assign.size();
        if (task == taskCount) {
            result.feasible = true;
            result.minCost = current.g;
            result.taskToPerson = std::move(current.assign);
            return result;
        }

        for (std::size_t person = 0; person < personCount; ++person) {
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

            frontier.push(std::move(child));
            ++result.generatedNodes;
        }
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

AssignmentResult solveAssignment(const CostMatrix& cost, SolveMode mode) {
    AssignmentResult invalid;
    invalid.mode = mode;
    if (!isValidCostMatrix(cost)) {
        return invalid;
    }
    if (mode == SolveMode::BestFirstAStar) {
        return runBestFirstAStar(cost);
    }
    return runDfsFamily(cost, mode);
}

} // namespace b5
