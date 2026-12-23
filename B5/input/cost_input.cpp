// 文件首行是人数和任务数，之后每行一个人。先读完整张临时矩阵，成功后才替换输出。

#include "input/cost_input.hpp"

#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <utility>

namespace b5 {

namespace {

// 剥离行首可能附带的 UTF-8 BOM，避免首行解析失败。
void stripUtf8Bom(std::string& text) {
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }
}

// 严格解析单个完整整数字符串，避免流提取吞掉小数点或字母后缀。
bool parseStrictLongLong(const std::string& token, long long& value) {
    if (token.empty()) {
        return false;
    }
    char* endPtr = nullptr;
    errno = 0;
    const long long parsed = std::strtoll(token.c_str(), &endPtr, 10);
    if (errno == ERANGE || endPtr != token.c_str() + token.size()) {
        return false;
    }
    value = parsed;
    return true;
}

// 解析非负 int 费用值，拒绝负数、小数、非法字符及超出 int 范围的数值。
bool parseNonNegativeInt(const std::string& token, int& value, std::string& reason) {
    long long parsed = 0;
    if (!parseStrictLongLong(token, parsed)) {
        reason = "不是合法整数 \"" + token + "\"";
        return false;
    }
    if (parsed < 0) {
        reason = "费用不能为负数（当前为 " + token + "）";
        return false;
    }
    if (parsed > std::numeric_limits<int>::max()) {
        reason = "费用超出 int 最大范围（当前为 " + token + "）";
        return false;
    }
    value = static_cast<int>(parsed);
    return true;
}

// 校验人数 n 与任务数 m 满足 n > 0、m > 0、n >= m，且尺寸在安全上限内。
// 每项任务占用一个人，任务多于人数时无解。在分配存储前就拒绝越界维度。
bool validateDimensions(long long n, long long m, std::string& errorMessage) {
    if (n <= 0 || m <= 0) {
        errorMessage = "人数 n 和任务数 m 必须为正整数";
        return false;
    }
    if (n < m) {
        errorMessage = "人数 n 不能小于任务数 m（要求 n >= m，当前 n=" + std::to_string(n) +
                       ", m=" + std::to_string(m) + "）";
        return false;
    }
    if (n > kMaxCostMatrixDimension || m > kMaxCostMatrixDimension) {
        errorMessage =
            "矩阵维度过大（单项不得超过 " + std::to_string(kMaxCostMatrixDimension) + "）";
        return false;
    }
    return true;
}

// 逐行解析首行维度：首行必须恰好包含人数 n 与任务数 m 两个整数，不允许缺失或附带多余项。
bool parseHeaderLine(std::string headerLine,
                     long long& n,
                     long long& m,
                     std::string& errorMessage) {
    stripUtf8Bom(headerLine);
    std::istringstream headerStream(headerLine);
    std::string nToken;
    std::string mToken;
    std::string extra;
    if (!(headerStream >> nToken >> mToken) || (headerStream >> extra)) {
        errorMessage = "首行格式错误：首行必须恰好包含人数 n 和任务数 m 两个整数";
        return false;
    }
    if (!parseStrictLongLong(nToken, n) || !parseStrictLongLong(mToken, m)) {
        errorMessage = "人数 n 或任务数 m 不是合法整数";
        return false;
    }
    return validateDimensions(n, m, errorMessage);
}

// 逐行解析单个人员的费用行：该行必须恰好包含 cols 项非负整数费用，禁止跨行拼凑。
// 按行确认人数和任务的对应关系，空白隔开费用，负数或多余数据都不能混进去。
bool parseCostRowLine(const std::string& rowLine,
                      std::size_t person,
                      CostMatrix& matrix,
                      std::string& errorMessage) {
    std::istringstream rowStream(rowLine);
    for (std::size_t task = 0; task < matrix.cols(); ++task) {
        std::string token;
        if (!(rowStream >> token)) {
            errorMessage = "第 " + std::to_string(person + 1) + " 行（人员 " +
                           std::to_string(person + 1) + "）仅提供了 " + std::to_string(task) +
                           " 项费用，需要恰好 " + std::to_string(matrix.cols()) + " 项";
            return false;
        }
        int cost = 0;
        std::string reason;
        if (!parseNonNegativeInt(token, cost, reason)) {
            errorMessage = "第 " + std::to_string(person + 1) + " 行第 " +
                           std::to_string(task + 1) + " 列数据非法：" + reason;
            return false;
        }
        matrix.at(person, task) = cost;
    }
    std::string extraCell;
    if (rowStream >> extraCell) {
        errorMessage = "第 " + std::to_string(person + 1) + " 行（人员 " +
                       std::to_string(person + 1) + "）输入的列数超过 " +
                       std::to_string(matrix.cols()) + " 列（多余项 \"" + extraCell + "\"）";
        return false;
    }
    return true;
}

} // namespace

bool readCostMatrix(std::istream& in, CostMatrix& out, std::string& errorMessage) {
    return readCostMatrix(in, out, errorMessage, std::numeric_limits<std::size_t>::max());
}

bool readCostMatrix(std::istream& in, CostMatrix& out, std::string& errorMessage,
                    std::size_t maxCells) {
    errorMessage.clear();

    std::string headerLine;
    if (!std::getline(in, headerLine)) {
        errorMessage = "输入不完整：缺少人数 n 或任务数 m";
        return false;
    }

    long long n = 0;
    long long m = 0;
    if (!parseHeaderLine(std::move(headerLine), n, m, errorMessage)) {
        return false;
    }
    if (static_cast<std::size_t>(n) > maxCells / static_cast<std::size_t>(m)) {
        errorMessage = "费用矩阵不能超过 " + std::to_string(maxCells) + " 个单元格";
        return false;
    }

    CostMatrix matrix(static_cast<std::size_t>(n), static_cast<std::size_t>(m));
    // 一行对应一个人。少一格就应指出这一行有误，不能拿下一行的第一个数来凑。
    // 临时矩阵读完所有人员之后，还要继续检查末尾有没有多余内容。
    for (std::size_t person = 0; person < matrix.rows(); ++person) {
        std::string rowLine;
        if (!std::getline(in, rowLine)) {
            errorMessage = "费用数据不完整：缺少第 " + std::to_string(person + 1) +
                           " 行（人员 " + std::to_string(person + 1) + "）的费用数据";
            return false;
        }
        if (!parseCostRowLine(rowLine, person, matrix, errorMessage)) {
            return false;
        }
    }

    // 允许文件末尾有纯空白行，但出现任何非空白 token 视为多余数据。
    std::string trailingLine;
    while (std::getline(in, trailingLine)) {
        std::istringstream trailingStream(trailingLine);
        std::string extraToken;
        if (trailingStream >> extraToken) {
            errorMessage = "矩阵之后存在多余数据 \"" + extraToken + "\"，请检查行数是否与 n 一致";
            return false;
        }
    }
    if (in.bad()) {
        errorMessage = "读取费用数据失败";
        return false;
    }

    // 只在完整读取成功后交出矩阵。某行出错时，调用方可以继续使用原来的数据。
    out = std::move(matrix);
    return true;
}

bool loadCostMatrixFromFile(const std::string& filePath,
                            CostMatrix& out,
                            std::string& errorMessage) {
    errorMessage.clear();
    // Qt 传来的是 UTF-8 路径，Windows 下先转为文件系统原生路径，保留中文目录名。
    std::ifstream file(std::filesystem::u8path(filePath));
    if (!file.is_open()) {
        errorMessage = "无法打开费用矩阵文件：" + filePath;
        return false;
    }
    return readCostMatrix(file, out, errorMessage);
}

bool readCostMatrixInteractive(std::istream& in,
                               std::ostream& out,
                               CostMatrix& matrix,
                               std::string& errorMessage) {
    errorMessage.clear();
    out << "请输入人数 n 和任务数 m（用空格分隔，要求 n >= m > 0）：";
    out.flush();

    std::string headerLine;
    if (!std::getline(in, headerLine)) {
        errorMessage = "输入已提前结束";
        return false;
    }

    long long n = 0;
    long long m = 0;
    if (!parseHeaderLine(std::move(headerLine), n, m, errorMessage)) {
        return false;
    }

    CostMatrix parsed(static_cast<std::size_t>(n), static_cast<std::size_t>(m));
    out << "请依次输入 " << n << " 行，每行 " << m << " 个非负整数（第 i 行表示人员 i 完成各任务的费用）：\n";
    for (std::size_t person = 0; person < parsed.rows(); ++person) {
        out << "人员 " << (person + 1) << " > ";
        out.flush();
        std::string rowLine;
        if (!std::getline(in, rowLine)) {
            errorMessage = "输入已提前结束：缺少人员 " + std::to_string(person + 1) + " 的费用行";
            return false;
        }
        if (!parseCostRowLine(rowLine, person, parsed, errorMessage)) {
            return false;
        }
    }

    matrix = std::move(parsed);
    return true;
}

} // namespace b5
