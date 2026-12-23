// 命令行、图形版和工作台共同调用 solveAssignment。传入样例路径和 --mode all 可复核四种策略。
// 先看 main 如何选输入，再看 executeAndPrint 如何把同一矩阵传给求解器。

#include "input/cost_input.hpp"
#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"
#include "output/assignment_output.hpp"
#include "solver/assignment_solver.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {

struct CliOptions {
    std::string filePath;
    b5::SolveMode mode = b5::SolveMode::BranchAndBoundDfs;
    bool compareAll = false;
    bool showStats = false;
    bool showHelp = false;
};

// 检测标准输入是否连接交互终端，用于区分管道重定向与直接双击/终端运行。
bool isStdinInteractive() {
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}

// 在 Windows 控制台启用 UTF-8 编码，避免中文提示与结果出现乱码。
void configureConsoleUtf8() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

void printUsage(std::ostream& out, const char* programName) {
    out << "用法：\n"
        << "  " << programName << " [文件路径] [--mode <naive|prune|bnb|astar|all>] [--stats]\n\n"
        << "说明：\n"
        << "  - 指定文件路径时直接读取该文件并输出最佳任务分配方案；\n"
        << "  - 未指定文件但通过管道/重定向提供输入时，直接从标准输入读取；\n"
        << "  - 无参数在交互终端直接运行时，自动进入交互菜单。\n\n"
        << "选项：\n"
        << "  --mode <策略>   选择搜索策略（默认 bnb）：\n"
        << "                  naive = 朴素 DFS，prune = 上界剪枝 DFS，\n"
        << "                  bnb = DFS 分支限界，astar = Best-First A*，\n"
        << "                  all = 依次运行全部四种策略并打印节点数对比表\n"
        << "  --stats         输出状态空间树展开与剪枝统计信息\n"
        << "  -h, --help      显示本帮助信息\n";
}

// 判断策略文本是否为不区分大小写的 "all"。
bool isAllModeText(const std::string& text) {
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return lower == "all";
}

// 先解析参数，再决定读文件还是读标准输入。算法名称集中交给求解器解析，避免不同入口认不同缩写。
bool parseArguments(int argc, char* argv[], CliOptions& options, std::string& errorMessage) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            options.showHelp = true;
            return true;
        }
        if (arg == "--stats") {
            options.showStats = true;
            continue;
        }
        if (arg == "--mode") {
            if (i + 1 >= argc) {
                errorMessage = "参数 --mode 缺少策略名称（可选：naive/prune/bnb/astar/all）";
                return false;
            }
            const std::string modeText = argv[++i];
            if (isAllModeText(modeText)) {
                options.compareAll = true;
            } else if (!b5::parseSolveMode(modeText, options.mode)) {
                errorMessage = "未知的搜索策略 \"" + modeText +
                               "\"（可选：naive/prune/bnb/astar/all）";
                return false;
            } else {
                options.compareAll = false;
            }
            continue;
        }
        if (!arg.empty() && arg[0] == '-') {
            errorMessage = "未知选项 \"" + arg + "\"，请使用 --help 查看用法";
            return false;
        }
        if (!options.filePath.empty()) {
            errorMessage = "仅支持指定一个费用矩阵文件路径，多余参数：\"" + arg + "\"";
            return false;
        }
        options.filePath = arg;
    }
    return true;
}

// 探测默认样例路径，兼容在发布包目录、B5 目录以及仓库根目录启动。
std::string resolveDefaultSamplePath(const char* argv0) {
    std::vector<std::string> candidates = {
        "data/assignment.txt",
        "B5/data/assignment.txt",
    };

    if (argv0 != nullptr) {
        const std::string exePath = argv0;
        const std::size_t slashPos = exePath.find_last_of("/\\");
        if (slashPos != std::string::npos) {
            candidates.push_back(exePath.substr(0, slashPos + 1) + "data/assignment.txt");
        }
    }

    for (const auto& path : candidates) {
        std::ifstream probe(path);
        if (probe.is_open()) {
            return path;
        }
    }
    return "data/assignment.txt";
}

// 选择 all 时轮流运行四种策略。这里显示的是实际求解统计，不包含工作台事件回放的时间。
void executeAndPrint(const b5::CostMatrix& matrix,
                     const CliOptions& options,
                     bool showMatrix) {
    if (showMatrix) {
        b5::printCostMatrix(std::cout, matrix);
        std::cout << '\n';
    }

    if (options.compareAll) {
        const std::vector<b5::SolveMode> modes = {
            b5::SolveMode::BranchAndBoundDfs,
            b5::SolveMode::BestFirstAStar,
            b5::SolveMode::CostPrunedDfs,
            b5::SolveMode::NaiveDfs,
        };
        std::vector<b5::AssignmentResult> results;
        results.reserve(modes.size());
        for (b5::SolveMode mode : modes) {
            results.push_back(b5::solveAssignment(matrix, mode));
        }
        b5::printModeComparison(std::cout, matrix, results);
        return;
    }

    const b5::AssignmentResult result = b5::solveAssignment(matrix, options.mode);
    b5::printAssignmentResult(std::cout, matrix, result, options.showStats);
}

// 去除交互输入首尾的空白字符与回车符，避免误输入空格导致选项识别失败。
std::string trimWhitespace(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

// 剥离 Windows 资源管理器“复制文件地址”或拖拽路径外层成对引号。
std::string stripMatchingQuotes(const std::string& text) {
    if (text.size() >= 2 &&
        ((text.front() == '"' && text.back() == '"') ||
         (text.front() == '\'' && text.back() == '\''))) {
        return text.substr(1, text.size() - 2);
    }
    return text;
}

int runInteractiveMenu(CliOptions options, const char* argv0) {
    std::cout << "================ B5 最佳任务分配方案求解器 ================\n";
    while (true) {
        const std::string modeLabel =
            options.compareAll ? "all（四策略对比）" : b5::solveModeName(options.mode);
        std::cout << "\n当前策略：" << modeLabel
                  << " | 统计输出：" << (options.showStats ? "开启" : "关闭") << '\n'
                  << "1. 加载默认样例并求解（data/assignment.txt）\n"
                  << "2. 指定文件路径读取并求解\n"
                  << "3. 手工录入费用矩阵并求解\n"
                  << "4. 切换求解策略（bnb / astar / prune / naive / all）\n"
                  << "5. 切换搜索统计显示\n"
                  << "0. 退出\n"
                  << "请选择操作 > ";
        std::cout.flush();

        std::string choice;
        if (!std::getline(std::cin, choice)) {
            break;
        }
        choice = trimWhitespace(choice);

        if (choice == "0" || choice == "q" || choice == "Q") {
            std::cout << "已退出。\n";
            break;
        }
        if (choice == "1") {
            const std::string samplePath = resolveDefaultSamplePath(argv0);
            b5::CostMatrix matrix;
            std::string errorMessage;
            if (!b5::loadCostMatrixFromFile(samplePath, matrix, errorMessage)) {
                std::cerr << "错误：" << errorMessage << '\n';
                continue;
            }
            std::cout << "已加载样例文件：" << samplePath << "\n\n";
            executeAndPrint(matrix, options, true);
            continue;
        }
        if (choice == "2") {
            std::cout << "请输入费用矩阵文件路径 > ";
            std::cout.flush();
            std::string path;
            if (!std::getline(std::cin, path)) {
                break;
            }
            path = stripMatchingQuotes(trimWhitespace(path));
            b5::CostMatrix matrix;
            std::string errorMessage;
            if (!b5::loadCostMatrixFromFile(path, matrix, errorMessage)) {
                std::cerr << "错误：" << errorMessage << '\n';
                continue;
            }
            std::cout << '\n';
            executeAndPrint(matrix, options, true);
            continue;
        }
        if (choice == "3") {
            b5::CostMatrix matrix;
            std::string errorMessage;
            if (!b5::readCostMatrixInteractive(std::cin, std::cout, matrix, errorMessage)) {
                std::cerr << "错误：" << errorMessage << '\n';
                continue;
            }
            std::cout << '\n';
            executeAndPrint(matrix, options, true);
            continue;
        }
        if (choice == "4") {
            std::cout << "请输入策略名（bnb / astar / prune / naive / all）> ";
            std::cout.flush();
            std::string modeText;
            if (!std::getline(std::cin, modeText)) {
                break;
            }
            modeText = trimWhitespace(modeText);
            if (isAllModeText(modeText)) {
                options.compareAll = true;
                std::cout << "已切换为四策略对比模式。\n";
            } else if (b5::parseSolveMode(modeText, options.mode)) {
                options.compareAll = false;
                std::cout << "已切换为：" << b5::solveModeName(options.mode) << '\n';
            } else {
                std::cerr << "错误：未知策略 \"" << modeText << "\"。\n";
            }
            continue;
        }
        if (choice == "5") {
            options.showStats = !options.showStats;
            std::cout << "搜索统计输出已" << (options.showStats ? "开启" : "关闭") << "。\n";
            continue;
        }

        std::cerr << "无效选项，请输入 0 到 5 之间的数字。\n";
    }
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    configureConsoleUtf8();

    CliOptions options;
    std::string errorMessage;
    if (!parseArguments(argc, argv, options, errorMessage)) {
        std::cerr << "错误：" << errorMessage << '\n';
        return 1;
    }
    if (options.showHelp) {
        printUsage(std::cout, argc > 0 ? argv[0] : "b5_assignment");
        return 0;
    }

    if (!options.filePath.empty()) {
        b5::CostMatrix matrix;
        if (!b5::loadCostMatrixFromFile(options.filePath, matrix, errorMessage)) {
            std::cerr << "错误：" << errorMessage << '\n';
            return 1;
        }
        executeAndPrint(matrix, options, false);
        return 0;
    }

    if (!isStdinInteractive()) {
        b5::CostMatrix matrix;
        if (!b5::readCostMatrix(std::cin, matrix, errorMessage)) {
            std::cerr << "错误：" << errorMessage << '\n';
            return 1;
        }
        executeAndPrint(matrix, options, false);
        return 0;
    }

    return runInteractiveMenu(options, argc > 0 ? argv[0] : nullptr);
}
