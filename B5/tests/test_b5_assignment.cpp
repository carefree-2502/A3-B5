// 先用小矩阵枚举作参照，再比较四种策略的费用。固定矩阵还能核对各自的展开与剪枝数。

// B5 最佳任务分配方案独立单元测试：验证一维向量二维矩阵、输入校验、四种状态空间树策略与输出格式。

#include "input/cost_input.hpp"
#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"
#include "output/assignment_output.hpp"
#include "solver/assignment_solver.hpp"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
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

// 验证一个分配方案是合法的单射（每人至多承担一项任务）且费用之和等于记录的最小总费用。
void verifyFeasibleAssignment(const b5::CostMatrix& cost, const b5::AssignmentResult& result) {
    CHECK(result.feasible);
    CHECK(result.taskToPerson.size() == cost.cols());
    std::vector<bool> used(cost.rows(), false);
    long long summed = 0;
    for (std::size_t task = 0; task < cost.cols(); ++task) {
        const std::size_t person = result.taskToPerson[task];
        CHECK(person < cost.rows());
        if (person < cost.rows()) {
            CHECK(!used[person]);
            used[person] = true;
            summed += static_cast<long long>(cost.at(person, task));
        }
    }
    CHECK(summed == result.minCost);
}

// 场景 1：验证基于单个 STL 一维 std::vector 的二维矩阵映射与越界保护。
void testCostMatrixOneDimensionalLayout() {
    b5::CostMatrix matrix(2, 3, 0);
    CHECK(!matrix.empty());
    CHECK(matrix.rows() == 2);
    CHECK(matrix.cols() == 3);
    CHECK(matrix.size() == 6);
    CHECK(matrix.indexOf(0, 0) == 0);
    CHECK(matrix.indexOf(0, 2) == 2);
    CHECK(matrix.indexOf(1, 0) == 3);
    CHECK(matrix.indexOf(1, 2) == 5);

    matrix.at(0, 1) = 42;
    matrix.at(1, 2) = 99;
    CHECK(matrix.rawData().size() == 6);
    CHECK(matrix.rawData()[1] == 42);
    CHECK(matrix.rawData()[5] == 99);

    bool threwOutOfRange = false;
    try {
        (void)matrix.at(2, 0);
    } catch (const std::out_of_range&) {
        threwOutOfRange = true;
    }
    CHECK(threwOutOfRange);

    // 调整尺寸触发超限或溢出异常时，必须完整保留原 2x2 矩阵的维度和已填费用。
    b5::CostMatrix guarded(2, 2, 0);
    guarded.at(0, 0) = 10;
    guarded.at(0, 1) = 20;
    guarded.at(1, 0) = 30;
    guarded.at(1, 1) = 40;

    bool threwLengthError = false;
    try {
        const std::size_t tooMany = guarded.rawData().max_size() + 1;
        guarded.resize(1, tooMany, 0);
    } catch (const std::length_error&) {
        threwLengthError = true;
    } catch (const std::bad_alloc&) {
        threwLengthError = true;
    }
    CHECK(threwLengthError);
    CHECK(guarded.rows() == 2);
    CHECK(guarded.cols() == 2);
    CHECK(guarded.size() == 4);
    CHECK(guarded.at(0, 0) == 10);
    CHECK(guarded.at(0, 1) == 20);
    CHECK(guarded.at(1, 0) == 30);
    CHECK(guarded.at(1, 1) == 40);

    bool threwOverflow = false;
    try {
        guarded.resize(std::numeric_limits<std::size_t>::max(), 2, 0);
    } catch (const std::overflow_error&) {
        threwOverflow = true;
    }
    CHECK(threwOverflow);
    CHECK(guarded.rows() == 2);
    CHECK(guarded.cols() == 2);
    CHECK(guarded.at(0, 0) == 10);
    CHECK(guarded.at(1, 1) == 40);
}

// 场景 2：验证固定 4x3 样例（B5/data/assignment.txt）的最优解与四种搜索策略精确节点数。
void testOfficialSampleAndPruningProgression() {
    b5::CostMatrix matrix;
    std::string errorMessage;
    CHECK(b5::loadCostMatrixFromFile("B5/data/assignment.txt", matrix, errorMessage));
    CHECK(errorMessage.empty());
    CHECK(matrix.rows() == 4);
    CHECK(matrix.cols() == 3);

    const auto naive = b5::solveAssignment(matrix, b5::SolveMode::NaiveDfs);
    const auto prune = b5::solveAssignment(matrix, b5::SolveMode::CostPrunedDfs);
    const auto bnb = b5::solveAssignment(matrix, b5::SolveMode::BranchAndBoundDfs);
    const auto astar = b5::solveAssignment(matrix, b5::SolveMode::BestFirstAStar);

    const std::vector<std::size_t> expectedAssign = {1, 0, 2};
    for (const auto& res : {naive, prune, bnb, astar}) {
        verifyFeasibleAssignment(matrix, res);
        CHECK(res.minCost == 9);
        CHECK(res.taskToPerson == expectedAssign);
    }

    // 与手工演推的状态空间树节点数严格对齐：41 -> 27 -> 17 -> 10（出队 4）
    CHECK(naive.expandedNodes == 41);
    CHECK(naive.prunedBranches == 0);
    CHECK(naive.generatedNodes == 41);

    CHECK(prune.expandedNodes == 13);
    CHECK(prune.prunedBranches == 14);
    CHECK(prune.generatedNodes == 27);

    CHECK(bnb.expandedNodes == 9);
    CHECK(bnb.prunedBranches == 8);
    CHECK(bnb.generatedNodes == 17);

    CHECK(astar.expandedNodes == 4);
    CHECK(astar.prunedBranches == 0);
    CHECK(astar.generatedNodes == 10);
}

// 场景 3：方阵 n == m、单任务 m == 1、退化 1x1 以及全等/零费用并列最优边界。
void testBoundaryCases() {
    // 3x3 方阵：最优为 (P1->T2=2, P2->T1=3, P3->T3=1)，总费用 6
    {
        std::istringstream in("3 3\n9 2 7\n3 6 8\n5 8 1\n");
        b5::CostMatrix m;
        std::string err;
        CHECK(b5::readCostMatrix(in, m, err));
        for (auto mode : {b5::SolveMode::NaiveDfs, b5::SolveMode::CostPrunedDfs,
                          b5::SolveMode::BranchAndBoundDfs, b5::SolveMode::BestFirstAStar}) {
            const auto res = b5::solveAssignment(m, mode);
            verifyFeasibleAssignment(m, res);
            CHECK(res.minCost == 6);
        }
    }

    // 1x1 最小合法矩阵
    {
        b5::CostMatrix m(1, 1, 7);
        const auto res = b5::solveAssignment(m);
        verifyFeasibleAssignment(m, res);
        CHECK(res.minCost == 7);
        CHECK(res.taskToPerson[0] == 0);
    }

    // 4x1 单任务：应选列最小所在人员 P3（下标 2，费用 0）
    {
        std::istringstream in("4 1\n5\n3\n0\n4\n");
        b5::CostMatrix m;
        std::string err;
        CHECK(b5::readCostMatrix(in, m, err));
        const auto res = b5::solveAssignment(m);
        verifyFeasibleAssignment(m, res);
        CHECK(res.minCost == 0);
        CHECK(res.taskToPerson[0] == 2);
    }

    // 全相等费用（5x5 全为 10）：验证 >= 剪枝避免组合爆炸且返回确定性字典序首解 {0,1,2,3,4}
    {
        b5::CostMatrix m(5, 5, 10);
        const auto bnb = b5::solveAssignment(m, b5::SolveMode::BranchAndBoundDfs);
        const auto astar = b5::solveAssignment(m, b5::SolveMode::BestFirstAStar);
        verifyFeasibleAssignment(m, bnb);
        verifyFeasibleAssignment(m, astar);
        CHECK(bnb.minCost == 50);
        CHECK(astar.minCost == 50);
        const std::vector<std::size_t> expected = {0, 1, 2, 3, 4};
        CHECK(bnb.taskToPerson == expected);
        CHECK(bnb.expandedNodes == 6);
    }
}

// 场景 4：大费用累计防 32 位 int 溢出（3 个接近 10^9 的费用累加超过 INT_MAX）。
void testLargeCostNoOverflow() {
    b5::CostMatrix m(3, 3, 1000000000);
    m.at(0, 0) = 900000000;
    m.at(1, 1) = 900000000;
    m.at(2, 2) = 900000000;

    const auto bnb = b5::solveAssignment(m, b5::SolveMode::BranchAndBoundDfs);
    const auto astar = b5::solveAssignment(m, b5::SolveMode::BestFirstAStar);
    verifyFeasibleAssignment(m, bnb);
    verifyFeasibleAssignment(m, astar);
    CHECK(bnb.minCost == 2700000000LL);
    CHECK(astar.minCost == 2700000000LL);
}

// 场景 5：固定种子随机矩阵差分测试，确保四种策略的最优总费用始终完全一致。
void testDifferentialRandomMatrices() {
    std::mt19937 rng(20261204U);
    std::uniform_int_distribution<int> costDist(0, 50);

    for (int trial = 0; trial < 20; ++trial) {
        const std::size_t n = static_cast<std::size_t>(2 + (trial % 5)); // 2..6
        const std::size_t m = static_cast<std::size_t>(1 + (trial % n)); // 1..n
        b5::CostMatrix matrix(n, m);
        for (std::size_t r = 0; r < n; ++r) {
            for (std::size_t c = 0; c < m; ++c) {
                matrix.at(r, c) = costDist(rng);
            }
        }

        // 同一张表交给四种策略，先分别查人选是否合法，再比较费用。两份不同分配可以同样便宜。
        // 几种算法共用矩阵和下标函数，还需要另用手算或独立枚举排除共同错误。
        const auto naive = b5::solveAssignment(matrix, b5::SolveMode::NaiveDfs);
        const auto prune = b5::solveAssignment(matrix, b5::SolveMode::CostPrunedDfs);
        const auto bnb = b5::solveAssignment(matrix, b5::SolveMode::BranchAndBoundDfs);
        const auto astar = b5::solveAssignment(matrix, b5::SolveMode::BestFirstAStar);

        for (const auto& res : {naive, prune, bnb, astar}) {
            verifyFeasibleAssignment(matrix, res);
            CHECK(res.minCost == naive.minCost);
        }
        CHECK(bnb.expandedNodes <= naive.expandedNodes);
        CHECK(prune.expandedNodes <= naive.expandedNodes);
    }
}

// 场景 6：输入校验拦截各类非法格式，并测试交互逐行读取接口。
void testInputValidationAndInteractiveReader() {
    const std::vector<std::string> badInputs = {
        "",                         // 空输入
        "2 3\n1 2 3\n4 5 6\n",      // n < m
        "0 0\n",                    // 非正维度
        "-2 1\n1\n2\n",             // 负维度
        "2 2\n1 -5\n2 3\n",         // 负费用
        "2 2\n1 2\n3\n",            // 缺少元素
        "2 2\n1 2.5\n3 4\n",        // 小数非法
        "2 2\n1 abc\n3 4\n",        // 非数字非法
        "2 2\n1 2\n3 4\n5\n",       // 多余数据
        "2 2\n1\n2 3 4\n",          // 跨行拼凑：第一行缺列、第二行多列
        "2 2 1\n2 3\n4 5\n",        // 首行附带多余数字
        "2\n2\n1 2\n3 4\n",         // 首行缺少任务数 m
        "2 2\n1 2 3\n4 5\n",        // 单行多列
    };

    for (const auto& raw : badInputs) {
        std::istringstream in(raw);
        b5::CostMatrix m;
        std::string err;
        CHECK(!b5::readCostMatrix(in, m, err));
        CHECK(!err.empty());
    }

    // 允许矩阵末尾存在纯空白行
    {
        std::istringstream in("2 2\n4 1\n2 5\n\n   \n");
        b5::CostMatrix m;
        std::string err;
        CHECK(b5::readCostMatrix(in, m, err));
        CHECK(err.empty());
        CHECK(m.rows() == 2 && m.cols() == 2);
        CHECK(m.at(0, 0) == 4 && m.at(0, 1) == 1 && m.at(1, 0) == 2 && m.at(1, 1) == 5);
    }

    // 不存在的文件
    {
        b5::CostMatrix m;
        std::string err;
        CHECK(!b5::loadCostMatrixFromFile("B5/data/nonexistent_sample.txt", m, err));
        CHECK(!err.empty());
    }

    // 带 UTF-8 BOM 的流输入（兼容 Windows 记事本或 PowerShell 管道）
    {
        std::istringstream in("\xEF\xBB\xBF" "2 2\n4 1\n2 5\n");
        b5::CostMatrix m;
        std::string err;
        CHECK(b5::readCostMatrix(in, m, err));
        CHECK(err.empty());
        const auto res = b5::solveAssignment(m);
        CHECK(res.feasible && res.minCost == 3);
    }

    // 交互逐行输入合法样例
    {
        std::istringstream in("2 2\n4 1\n2 5\n");
        std::ostringstream promptOut;
        b5::CostMatrix m;
        std::string err;
        CHECK(b5::readCostMatrixInteractive(in, promptOut, m, err));
        CHECK(err.empty());
        const auto res = b5::solveAssignment(m);
        CHECK(res.feasible && res.minCost == 3);
    }

    // 直接向求解器传入非法矩阵（含负费用或 n < m）应返回 feasible == false
    {
        b5::CostMatrix invalidDim(2, 3, 1);
        CHECK(!b5::solveAssignment(invalidDim).feasible);

        b5::CostMatrix negativeCell(2, 2, 1);
        negativeCell.at(1, 0) = -1;
        CHECK(!b5::solveAssignment(negativeCell).feasible);
    }
}

// 场景 7：策略名称解析与格式化输出验证。
void testModeParsingAndOutputFormatting() {
    b5::SolveMode parsed = b5::SolveMode::NaiveDfs;
    CHECK(b5::parseSolveMode("bnb", parsed) && parsed == b5::SolveMode::BranchAndBoundDfs);
    CHECK(b5::parseSolveMode("ASTAR", parsed) && parsed == b5::SolveMode::BestFirstAStar);
    CHECK(b5::parseSolveMode("prune", parsed) && parsed == b5::SolveMode::CostPrunedDfs);
    CHECK(b5::parseSolveMode("naive", parsed) && parsed == b5::SolveMode::NaiveDfs);
    CHECK(!b5::parseSolveMode("invalid-mode", parsed));

    b5::CostMatrix m;
    std::string err;
    CHECK(b5::loadCostMatrixFromFile("B5/data/assignment.txt", m, err));
    const auto res = b5::solveAssignment(m, b5::SolveMode::BranchAndBoundDfs);

    // 下界函数入参维度不匹配时应抛 invalid_argument
    {
        b5::CostMatrix m(3, 2, 1);
        std::vector<bool> wrongUsed(2, false);
        bool threwInvalidArg = false;
        try {
            (void)b5::computeAvailableColumnLowerBound(m, 0, wrongUsed);
        } catch (const std::invalid_argument&) {
            threwInvalidArg = true;
        }
        CHECK(threwInvalidArg);
    }

    std::ostringstream out;
    b5::printCostMatrix(out, m);
    b5::printAssignmentResult(out, m, res, true);
    b5::printModeComparison(out, m, {res, b5::solveAssignment(m, b5::SolveMode::BestFirstAStar)});
    const std::string text = out.str();
    CHECK(text.find("最小总费用：9") != std::string::npos);
    CHECK(text.find("任务 1 -> 人员 2") != std::string::npos);
    CHECK(text.find("剪枝拦截 = 8") != std::string::npos);
    CHECK(text.find("不同搜索策略状态空间树规模对比") != std::string::npos);
}

} // namespace

int main() {
    testCostMatrixOneDimensionalLayout();
    testOfficialSampleAndPruningProgression();
    testBoundaryCases();
    testLargeCostNoOverflow();
    testDifferentialRandomMatrices();
    testInputValidationAndInteractiveReader();
    testModeParsingAndOutputFormatting();

    if (g_failures > 0) {
        std::cerr << "B5 单元测试失败，共 " << g_failures << " 项未通过。\n";
        return EXIT_FAILURE;
    }
    std::cout << "B5 单元测试全部通过。\n";
    return EXIT_SUCCESS;
}
