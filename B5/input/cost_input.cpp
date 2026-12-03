#include "input/cost_input.hpp"

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

namespace b5 {

namespace {

// 剥离行首可能附带的 UTF-8 BOM，避免交互首行解析失败。
void stripUtf8Bom(std::string& text) {
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }
}

// 消费输入流开头可选的 UTF-8 BOM（兼容 BOM 后紧跟空白或数字的情况）。
void consumeOptionalUtf8Bom(std::istream& in) {
    if (in.peek() != 0xEF) {
        return;
    }
    char bom[3] = {};
    in.read(bom, 3);
    const std::streamsize readCount = in.gcount();
    if (readCount == 3 && static_cast<unsigned char>(bom[0]) == 0xEF &&
        static_cast<unsigned char>(bom[1]) == 0xBB &&
        static_cast<unsigned char>(bom[2]) == 0xBF) {
        return;
    }
    in.clear();
    for (std::streamsize i = readCount; i > 0; --i) {
        in.putback(bom[i - 1]);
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
bool validateDimensions(long long n, long long m, std::string& errorMessage) {
    constexpr long long kMaxDimension = 10000;
    if (n <= 0 || m <= 0) {
        errorMessage = "人数 n 和任务数 m 必须为正整数";
        return false;
    }
    if (n < m) {
        errorMessage = "人数 n 不能小于任务数 m（要求 n >= m，当前 n=" + std::to_string(n) +
                       ", m=" + std::to_string(m) + "）";
        return false;
    }
    if (n > kMaxDimension || m > kMaxDimension) {
        errorMessage = "矩阵维度过大（单项不得超过 " + std::to_string(kMaxDimension) + "）";
        return false;
    }
    return true;
}

} // namespace

bool readCostMatrix(std::istream& in, CostMatrix& out, std::string& errorMessage) {
    errorMessage.clear();
    consumeOptionalUtf8Bom(in);

    std::string nToken;
    std::string mToken;
    if (!(in >> nToken >> mToken)) {
        errorMessage = "输入不完整：缺少人数 n 或任务数 m";
        return false;
    }

    long long n = 0;
    long long m = 0;
    if (!parseStrictLongLong(nToken, n) || !parseStrictLongLong(mToken, m)) {
        errorMessage = "人数 n 或任务数 m 不是合法整数";
        return false;
    }
    if (!validateDimensions(n, m, errorMessage)) {
        return false;
    }

    CostMatrix matrix(static_cast<std::size_t>(n), static_cast<std::size_t>(m));
    for (std::size_t person = 0; person < matrix.rows(); ++person) {
        for (std::size_t task = 0; task < matrix.cols(); ++task) {
            std::string token;
            if (!(in >> token)) {
                errorMessage = "费用数据不完整：缺少第 " + std::to_string(person + 1) +
                               " 行（人员 " + std::to_string(person + 1) + "）第 " +
                               std::to_string(task + 1) + " 列（任务 " +
                               std::to_string(task + 1) + "）的费用";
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
    }

    std::string extraToken;
    if (in >> extraToken) {
        errorMessage = "矩阵之后存在多余数据 \"" + extraToken + "\"，请检查行列数是否与 n、m 一致";
        return false;
    }

    out = std::move(matrix);
    return true;
}

bool loadCostMatrixFromFile(const std::string& filePath,
                            CostMatrix& out,
                            std::string& errorMessage) {
    errorMessage.clear();
    std::ifstream file(filePath);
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
    stripUtf8Bom(headerLine);
    std::istringstream headerStream(headerLine);
    std::string nToken;
    std::string mToken;
    std::string extra;
    if (!(headerStream >> nToken >> mToken) || (headerStream >> extra)) {
        errorMessage = "首行格式错误，请输入恰好两个整数 n 和 m";
        return false;
    }

    long long n = 0;
    long long m = 0;
    if (!parseStrictLongLong(nToken, n) || !parseStrictLongLong(mToken, m)) {
        errorMessage = "人数 n 或任务数 m 不是合法整数";
        return false;
    }
    if (!validateDimensions(n, m, errorMessage)) {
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
        std::istringstream rowStream(rowLine);
        for (std::size_t task = 0; task < parsed.cols(); ++task) {
            std::string token;
            if (!(rowStream >> token)) {
                errorMessage = "人员 " + std::to_string(person + 1) + " 仅输入了 " +
                               std::to_string(task) + " 项费用，需要 " + std::to_string(m) + " 项";
                return false;
            }
            int cost = 0;
            std::string reason;
            if (!parseNonNegativeInt(token, cost, reason)) {
                errorMessage = "人员 " + std::to_string(person + 1) + " 任务 " +
                               std::to_string(task + 1) + " 数据非法：" + reason;
                return false;
            }
            parsed.at(person, task) = cost;
        }
        std::string extraCell;
        if (rowStream >> extraCell) {
            errorMessage = "人员 " + std::to_string(person + 1) + " 输入的列数超过 " +
                           std::to_string(m) + " 列（多余项 \"" + extraCell + "\"）";
            return false;
        }
    }

    matrix = std::move(parsed);
    return true;
}

} // namespace b5
