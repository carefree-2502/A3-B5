// 从文件末尾的 solveAssignment 读起。前三种策略共用 DFS，A* 单独维护一个按估价排序的堆。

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
    // 仅按已花费用剪枝需要后续费用非负。若接下来可以拿到负费用，现在落后的分支仍有机会翻盘。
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
    // 事件计数、生成节点数、展开节点数是三件事。选择一个人、进入子节点、撤销选择都可以各记一步。
    // 先记下发生过一次事件，再判断是否还允许保存。因此总步数可以大于可播放的步数。
    // 这里的返回只结束记录工作，调用方还会继续搜索。上限为零表示不设上限。
    ++result.totalEvents;
    // 先计总数，再决定是否缓存。比如上限是 2，第 3 步起不再存，也不再回调，求解仍然继续。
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
    // 一层只决定一项任务。进入第 task 层时，前 task 项是有效分配，后面的旧值不要读。
    // usedPerson 反过来按人索引，一次判断就知道这一行还能不能选。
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
        // 搜索会反复修改同一个工作数组，回放却要保留过去的选择。因此这里只复制已经决定的前缀。
        // 候选被剪掉时它还没有正式写进数组，要把这次尝试的人也接到事件路径后面。
        event.path.reserve(event.depth);
        for (std::size_t i = 0; i < task && i < currentAssign.size(); ++i) {
            event.path.push_back(currentAssign[i]);
        }
        if (appendPerson && task < currentAssign.size()) {
            event.path.push_back(person);
        }
        deliverEvent(options, result, std::move(event));
    };

    // 递归入口只传深度和已经花的钱，路径和占用表由各层共用。每次返回前必须恢复本层改过的标记。
    std::function<void(std::size_t, long long)> dfs = [&](std::size_t task, long long curCost) {
        if (cancelled) {
            return;
        }
        if (options.shouldCancel && options.shouldCancel()) {
            cancelled = true;
            return;
        }
        // 能走进函数才算展开。包括根和叶，所以 4 人做 3 项时朴素搜索共进 1 + 4 + 12 + 24 = 41 次。
        // 递归真正走进来的节点才算展开，空分配的根和完成分配的叶子也算。
        // 这里为回放算一次入口下界。真正决定能否继续递归的是试选下一人时的判断。
        ++result.expandedNodes;
        // DFS 走到这里的节点既算生成也算展开。提前剪掉的候选只在剪枝处记一次生成。
        ++result.generatedNodes;

        // 这里重算入口下界是为回放提供数值。真正阻止递归的是下面对候选子节点的判断。
        const long long entryBound =
            record && mode == SolveMode::BranchAndBoundDfs
                ? computeAvailableColumnLowerBound(cost, task, usedPerson)
                : 0;
        emit(SearchEventKind::EnterNode, task, 0, curCost, entryBound, PruneReason::None, false);

        // 所有任务都选过人才有可行方案。首次到达叶子先设上界，以后只保留更便宜的完整路径。
        // 每深入一层只决定一项任务，深度等于任务数就得到一份完整分配。
        // 这里保留当前最好的路径副本。并列时不替换，所以最终只返回一份最低费用方案。
        if (task == taskCount) {
            if (!result.feasible || curCost < result.minCost) {
                result.feasible = true;
                result.minCost = curCost;
                // 复制此刻的分配。回溯还会继续改 currentAssign，若只引用原数组，最优路径会被后面的试探覆盖。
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
            // 跳过当前路径上已被占用的人员。比如任务一选了第 2 人，任务二只能试第 1、3、4 人。
            // 固定任务顺序后，每层只需要选一个没用过的人。跳过已用的人，就不会让一个人承担两项任务。
            // 进入下一层之前先把本格的费用加进来。当前任务对应列，候选人员对应行。
            if (usedPerson[person]) {
                continue;
            }
            // 当前格费用只加一次。用较宽的整数累计，单项能放进 int 不代表多项相加也能。
            const long long nextCost = curCost + static_cast<long long>(cost.at(person, task));

            // 上界来自已经找到的完整方案。只要求一个最优解，所以等于上界也不用再走。
            // 尚无完整方案时不能剪，默认费用值没有比较意义。
            // 已经有完整方案时才能比较。后面没有负费用，眼下已经追平或超过它，就找不到更低的总价。
            // 如果目标改成列出所有并列解，相等的分支也要保留，叶子更新逻辑还得配合修改。
            if (mode == SolveMode::CostPrunedDfs) {
                if (result.feasible && nextCost >= result.minCost) {
                    ++result.prunedBranches;
                    ++result.generatedNodes;
                    emit(SearchEventKind::Prune, task, person, nextCost, 0,
                         PruneReason::UpperBound, true);
                    continue;
                }
            }

            // 先占住本次候选，再估算剩余列。否则这位候选还能参与取最小值，估计会偏松。
            // 先标记这位候选不能再选，再从其余人里估计后续费用。已有完整方案时，才有可供比较的上界。
            // 如果在这里直接跳到下一位，就不会经过下面递归返回的恢复语句，所以跳过之前也必须释放人员。
            usedPerson[person] = true;
            long long childBound = 0;
            if (mode == SolveMode::BranchAndBoundDfs) {
                // 例：任务一、二选第 2、3 人，已花 6 + 1 = 7。第三列只剩第 1、4 人可选，最低还要 6。
                // 若当前最好是 9，单看 7 剪不掉，加上下界得到 13 才能放心剪。
                childBound = computeAvailableColumnLowerBound(cost, task + 1, usedPerson);
                if (result.feasible && nextCost + childBound >= result.minCost) {
                    ++result.prunedBranches;
                    ++result.generatedNodes;
                    emit(SearchEventKind::Prune, task, person, nextCost, childBound,
                         PruneReason::LowerBound, true);
                    // 这里会直接 continue，走不到递归返回后的恢复语句。漏掉这次恢复，下一条分支会少一个可选人。
                    usedPerson[person] = false;
                    continue;
                }
            }

            // 递归参数里的累计费用按值传入，返回时自然回到父层。人员表是各层共用的，必须手动恢复。
            // 分配数组只看当前深度以前的部分。下一次选择会覆盖这个位置，所以不需要把旧值清零。
            currentAssign[task] = person;
            emit(SearchEventKind::ChoosePerson, task, person, nextCost, childBound,
                 PruneReason::None, true);
            // 递归结束就把人还给同层的其他分支。累计费用按值传递，返回后自然恢复，无须再手工减一次。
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

    // 即使中途已经到过一片叶子，也可能还有更好的分支没搜到。
    // 收到取消时保留状态供界面解释，但不能再把已有分配当作证明了最优的答案。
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
    // DFS 只维护当前一条路。堆里的多条路要同时存在，因此每个节点都得保存自己的路径和占用表。
    struct SearchNode {
        long long f = 0;
        std::size_t seq = 0;
        long long g = 0;
        std::vector<std::size_t> assign;
        std::vector<bool> usedPerson;

        // 优先队列默认最大堆，此处配合 std::greater 实现按 f 升序、同 f 按入队序号升序弹出。
        // 估价相同按入队顺序取，保证固定输入下的展开顺序可复现。换成别的平局规则，节点数可能不同。
        // f 小的先出堆。估价一样时再比较入队序号，先生成的先取出。
        // 全 1 的二阶矩阵让所有估价都相同，这时序号就决定了为何第二条短路径会先于完整方案出堆。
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

    // 根还没有分配任何人，已付费用为零。把各列最低费用的和作为根的估价，先把根放进堆。
    // 优先队列按较小的估价先取。这里计了一次生成，还没有展开根。
    std::priority_queue<SearchNode, std::vector<SearchNode>, std::greater<SearchNode>> frontier;
    std::vector<bool> initUsed(personCount, false);
    // 根的实际费用是 0。样例三列最小值是 5、1、1，根估价为 7，但三项都选第 3 人并不合法。
    const long long rootBound = computeAvailableColumnLowerBound(cost, 0, initUsed);

    std::size_t nextSeq = 0;
    frontier.push(SearchNode{rootBound, nextSeq++, 0, {}, std::move(initUsed)});
    result.generatedNodes = 1;

    while (!frontier.empty()) {
        if (options.shouldCancel && options.shouldCancel()) {
            cancelled = true;
            break;
        }
        // 堆顶是所有待选路径中估价最小的一条。弹出后才记一次展开，单纯入堆只算生成。
        // 先从所有候选中取出估价最小的一个，才判断它有没有做完所有任务。
        // 完整方案的剩余费用为零。若还有更便宜的方案，它在堆里的某个前缀应当先于当前方案被取出。
        SearchNode current = frontier.top();
        frontier.pop();
        ++result.expandedNodes;

        const std::size_t task = current.assign.size();
        emit(SearchEventKind::EnterNode, task, 0, current.assign, current.g,
             current.f - current.g);

        if (task == taskCount) {
            result.feasible = true;
            // 此时完整方案已从堆顶取出。它的估价就是真实总费用，堆里其他方案的下界都不会更小。
            // 如果改成生成完整子节点时立即返回，就跳过了与堆里其他候选的比较。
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
            // 拷贝父节点的用人情况，再占住本次选择。兄弟节点从同一个父状态出发，不能彼此影响。
            // 同一个父节点会产生多个候选，它们可能同时留在堆里。每个候选都得有自己的一份人员标记和路径。
            // 在副本上追加一人、累计费用、估算剩余任务，再用两者的和决定优先级。
            child.usedPerson = current.usedPerson;
            child.usedPerson[person] = true;
            child.assign = current.assign;
            child.assign.push_back(person);
            child.g = current.g + static_cast<long long>(cost.at(person, task));
            const long long childBound =
                computeAvailableColumnLowerBound(cost, task + 1, child.usedPerson);
            child.f = child.g + childBound;
            child.seq = nextSeq++;

            // 进入堆的候选都算生成。样例生成 10 个、弹出 4 个，目标出堆时还剩 6 个，不能把它们算作剪枝。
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

// 只对还没分配的每一列，找未用人员中的最小费用。不同列暂时允许重复看中同一个人。
// 放宽限制后不会比真正能完成的方案更贵，所以可以作下界。求下界时绝不能修改占用表。
long long computeAvailableColumnLowerBound(const CostMatrix& cost,
                                           std::size_t startTask,
                                           const std::vector<bool>& usedPerson) {
    if (usedPerson.size() != cost.rows()) {
        throw std::invalid_argument("usedPerson 长度必须等于费用矩阵行数");
    }
    // 每个剩余任务单独找仍可用人员中的最低价。这里只读占用表，不把取到最低价的人真的分配出去。
    // 同一人可能被多列同时看中，估计会偏乐观。但任何合法补全在每一列都不可能比这个数更便宜。
    long long lowerBound = 0;
    for (std::size_t task = startTask; task < cost.cols(); ++task) {
        // 每换一列就要从头找最小值。扫描剩余 r 列、每列 n 行，时间为 O(nr)，只额外存几个变量。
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
    // 从这个公共入口先检查矩阵，再分成两条路。前三种策略只在深度优先内部改变剪枝条件。
    // 另一种策略每次从待选节点中找估价最小的，所以需要自己维护优先队列。
    AssignmentResult invalid;
    invalid.mode = mode;
    invalid.status = SolveStatus::InvalidInput;
    if (!isValidCostMatrix(cost)) {
        return invalid;
    }
    // 所有入口在这里分流。按估价选择下一个节点需要优先队列，其余三种只在深搜过程中改变剪枝规则。
    if (mode == SolveMode::BestFirstAStar) {
        return runBestFirstAStar(cost, options);
    }
    return runDfsFamily(cost, mode, options);
}

AssignmentResult solveAssignment(const CostMatrix& cost, SolveMode mode) {
    return solveAssignment(cost, mode, SolveOptions{});
}

} // namespace b5
