// 同一组输入比较四种策略。人为制造非法分配、超时和取消，检查它们不会被当作有效成绩。

// 成员 3 性能对比核心自测：不依赖 Qt，验证方案合法性校验、四种策略统计与超时/取消标记。
#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"
#include "model/performance.hpp"
#include "solver/assignment_solver.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool passed, const char* expression, int line) {
    if (!passed) {
        ++g_failures;
        std::cerr << "FAIL line " << line << ": " << expression << '\n';
    }
}

#define CHECK(expression) check((expression), #expression, __LINE__)

// 与 B5/data/assignment.txt 相同的 4 人 3 项任务费用样例。
b5::CostMatrix sampleMatrix() {
    b5::CostMatrix matrix(4, 3);
    const int data[12] = {9, 2, 7, 6, 4, 3, 5, 1, 1, 8, 7, 6};
    for (std::size_t row = 0; row < 4; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            matrix.at(row, column) = data[row * 3 + column];
        }
    }
    return matrix;
}

const b5::PerformanceRow* findRow(const b5::PerformanceReport& report, b5::SolveMode mode) {
    for (const b5::PerformanceRow& row : report.rows) {
        if (row.mode == mode) {
            return &row;
        }
    }
    return nullptr;
}

void testValidateAssignment() {
    const b5::CostMatrix matrix = sampleMatrix();
    const b5::AssignmentResult result =
        b5::solveAssignment(matrix, b5::SolveMode::BranchAndBoundDfs);
    std::string error;
    CHECK(b5::validateAssignment(matrix, result, error));
    CHECK(error.empty());

    // 同一人员被重复分配应判不合法。
    b5::AssignmentResult duplicate = result;
    duplicate.taskToPerson = {0, 0, 2};
    CHECK(!b5::validateAssignment(matrix, duplicate, error));
    CHECK(!error.empty());

    // 记录的最优费用与方案总费用不一致应判不合法。
    b5::AssignmentResult wrongCost = result;
    wrongCost.minCost += 1;
    CHECK(!b5::validateAssignment(matrix, wrongCost, error));

    // 没有可行方案与空矩阵都应判不合法。
    const b5::AssignmentResult infeasible;
    CHECK(!b5::validateAssignment(matrix, infeasible, error));
    const b5::CostMatrix empty;
    CHECK(!b5::validateAssignment(empty, result, error));
}

void testComparisonBasics() {
    const b5::CostMatrix matrix = sampleMatrix();
    b5::PerformanceOptions options;
    options.repetitions = 3;
    options.timeoutMilliseconds = 0.0; // 不限时
    const b5::PerformanceReport report = b5::runPerformanceComparison(matrix, options);

    CHECK(report.rows.size() == 4u);
    CHECK(report.completedCount == 4);
    CHECK(report.costsAgree);
    CHECK(report.commonMinCost == 9);
    CHECK(report.allPlansValid);
    CHECK(!report.hasTiedOptimalPlans);

    const b5::PerformanceRow* naive = findRow(report, b5::SolveMode::NaiveDfs);
    const b5::PerformanceRow* prune = findRow(report, b5::SolveMode::CostPrunedDfs);
    const b5::PerformanceRow* bnb = findRow(report, b5::SolveMode::BranchAndBoundDfs);
    const b5::PerformanceRow* astar = findRow(report, b5::SolveMode::BestFirstAStar);
    CHECK(naive != nullptr && prune != nullptr && bnb != nullptr && astar != nullptr);
    if (naive == nullptr || prune == nullptr || bnb == nullptr || astar == nullptr) {
        return;
    }

    // 节点统计与求解器固定样例口径一致：naive 41；prune 13/14/27；bnb 9/8/17；astar 出队 4、生成 10。
    CHECK(naive->status == b5::PerformanceStatus::Completed);
    CHECK(naive->result.expandedNodes == 41 && naive->result.prunedBranches == 0 &&
          naive->result.generatedNodes == 41);
    CHECK(prune->result.expandedNodes == 13 && prune->result.prunedBranches == 14 &&
          prune->result.generatedNodes == 27);
    CHECK(bnb->result.expandedNodes == 9 && bnb->result.prunedBranches == 8 &&
          bnb->result.generatedNodes == 17);
    CHECK(astar->result.expandedNodes == 4 && astar->result.prunedBranches == 0 &&
          astar->result.generatedNodes == 10);
    for (const b5::PerformanceRow* row : {naive, prune, bnb, astar}) {
        CHECK(row->completedRuns == 3);
        CHECK(row->medianMilliseconds >= 0.0);
    }
}

void testTimeoutIsMarkedSeparately() {
    const b5::CostMatrix matrix = sampleMatrix();
    b5::PerformanceOptions options;
    options.repetitions = 1;
    options.timeoutMilliseconds = 0.000001; // 极小阈值：每次求解都会超过
    const b5::PerformanceReport report = b5::runPerformanceComparison(matrix, options);

    CHECK(report.completedCount == 0);
    CHECK(report.rows.size() == 4u);
    for (const b5::PerformanceRow& row : report.rows) {
        CHECK(row.status == b5::PerformanceStatus::TimedOut);
        CHECK(row.completedRuns == 0);
        CHECK(row.medianMilliseconds == 0.0);
    }
}

void testCancelBeforeStart() {
    const b5::CostMatrix matrix = sampleMatrix();
    b5::PerformanceOptions options;
    options.repetitions = 2;
    options.timeoutMilliseconds = 0.0;
    const b5::PerformanceReport report =
        b5::runPerformanceComparison(matrix, options, []() { return true; });

    CHECK(report.completedCount == 0);
    for (const b5::PerformanceRow& row : report.rows) {
        CHECK(row.status == b5::PerformanceStatus::Cancelled);
        CHECK(row.completedRuns == 0);
    }
}

void testCancelBetweenStrategies() {
    const b5::CostMatrix matrix = sampleMatrix();
    b5::PerformanceOptions options;
    options.repetitions = 2;
    options.timeoutMilliseconds = 0.0;

    bool cancelAfterFirst = false;
    const b5::PerformanceReport report = b5::runPerformanceComparison(
        matrix, options, [&cancelAfterFirst]() { return cancelAfterFirst; },
        [&cancelAfterFirst](const b5::PerformanceRow&) { cancelAfterFirst = true; });

    CHECK(report.rows.size() == 4u);
    CHECK(report.rows[0].status == b5::PerformanceStatus::Completed);
    for (std::size_t index = 1; index < report.rows.size(); ++index) {
        CHECK(report.rows[index].status == b5::PerformanceStatus::Cancelled);
    }
    CHECK(report.completedCount == 1);
}

void testRowCallbackAndInvalidMatrix() {
    const b5::CostMatrix matrix = sampleMatrix();
    b5::PerformanceOptions options;
    options.repetitions = 1;
    options.timeoutMilliseconds = 0.0;

    int callbacks = 0;
    b5::runPerformanceComparison(
        matrix, options, {},
        [&callbacks](const b5::PerformanceRow& row) {
            CHECK(row.status == b5::PerformanceStatus::Completed);
            ++callbacks;
        });
    CHECK(callbacks == 4);

    const b5::CostMatrix empty;
    const b5::PerformanceReport report = b5::runPerformanceComparison(empty, options);
    CHECK(report.completedCount == 0);
    CHECK(!report.costsAgree);
    CHECK(!report.allPlansValid);
    for (const b5::PerformanceRow& row : report.rows) {
        CHECK(row.status == b5::PerformanceStatus::Failed);
    }
}

// 多个最优费用相同的方案（并列最优）也必须逐个按矩阵校验合法性。
void testTiedCostMatrixStillValidates() {
    b5::CostMatrix matrix(2, 2, 1); // 任意分配总费用都是 2
    b5::PerformanceOptions options;
    options.repetitions = 1;
    options.timeoutMilliseconds = 0.0;
    const b5::PerformanceReport report = b5::runPerformanceComparison(matrix, options);

    CHECK(report.completedCount == 4);
    CHECK(report.costsAgree);
    CHECK(report.commonMinCost == 2);
    CHECK(report.allPlansValid);
}

// 单次求解中途取消：应由受控求解器在节点粒度提前打断，不会跑完完整搜索树。
void testCancelMidSolve() {
    b5::CostMatrix matrix(7, 7);
    for (std::size_t r = 0; r < 7; ++r) {
        for (std::size_t c = 0; c < 7; ++c) {
            matrix.at(r, c) = static_cast<int>((r * 3 + c * 5) % 17 + 1);
        }
    }
    b5::PerformanceOptions options;
    options.repetitions = 1;
    options.timeoutMilliseconds = 0.0;

    int checks = 0;
    const b5::PerformanceReport report = b5::runPerformanceComparison(
        matrix, options, [&checks]() { return ++checks >= 25; });

    CHECK(report.rows.size() == 4u);
    CHECK(report.completedCount == 0);
    for (const b5::PerformanceRow& row : report.rows) {
        CHECK(row.status == b5::PerformanceStatus::Cancelled);
        CHECK(row.completedRuns == 0);
    }
    // 7×7 完整朴素树有超过 13000 个节点；中途取消后展开节点应远小于完整树规模。
    CHECK(report.rows[0].result.expandedNodes < 100u);
}

// 大矩阵单次超时：naive 策略应在中途被打断，避免一直阻塞到整棵树结束。
void testMidSolveTimeoutAbortsLargeSearch() {
    b5::CostMatrix matrix(10, 10);
    for (std::size_t r = 0; r < 10; ++r) {
        for (std::size_t c = 0; c < 10; ++c) {
            matrix.at(r, c) = static_cast<int>((r * 7 + c * 11) % 29 + 1);
        }
    }
    b5::PerformanceOptions options;
    options.repetitions = 1;
    options.timeoutMilliseconds = 15.0;

    const auto start = std::chrono::steady_clock::now();
    const b5::PerformanceReport report = b5::runPerformanceComparison(matrix, options);
    const double elapsedMs = std::chrono::duration<double, std::milli>(
                                 std::chrono::steady_clock::now() - start)
                                 .count();

    const b5::PerformanceRow* naive = findRow(report, b5::SolveMode::NaiveDfs);
    CHECK(naive != nullptr);
    if (naive != nullptr) {
        CHECK(naive->status == b5::PerformanceStatus::TimedOut);
        CHECK(naive->completedRuns == 0);
    }
    // 若无法中途打断，10×10 朴素 DFS 会展开约 986 万个节点；中途打断后总耗时应很快返回。
    CHECK(elapsedMs < 5000.0);
}

} // namespace

int main() {
    testValidateAssignment();
    testComparisonBasics();
    testTimeoutIsMarkedSeparately();
    testCancelBeforeStart();
    testCancelBetweenStrategies();
    testRowCallbackAndInvalidMatrix();
    testTiedCostMatrixStillValidates();
    testCancelMidSolve();
    testMidSolveTimeoutAbortsLargeSearch();

    if (g_failures == 0) {
        std::cout << "B5 成员 3 性能对比自测全部通过。\n";
        return EXIT_SUCCESS;
    }
    std::cout << g_failures << " CHECK(S) FAILED\n";
    return EXIT_FAILURE;
}
