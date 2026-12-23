// 一行少一个数要当场报错，不能从下一行借，否则后面每一项的人员和任务都会错位。
// 实现细节见同目录 cost_input.cpp。

#pragma once

#include "model/cost_matrix.hpp"

#include <cstddef>
#include <istream>
#include <ostream>
#include <string>

namespace b5 {

inline constexpr int kMaxCostMatrixDimension = 10000;

// 从输入流读取 n、m 和 n 行 m 列非负整数费用矩阵，并校验格式、范围与多余内容。
bool readCostMatrix(std::istream& in, CostMatrix& out, std::string& errorMessage);

// 编辑界面可以在读取首行后、分配矩阵前限制总单元格数。
bool readCostMatrix(std::istream& in, CostMatrix& out, std::string& errorMessage,
                    std::size_t maxCells);

// 从指定文本文件读取费用矩阵。
bool loadCostMatrixFromFile(const std::string& filePath,
                            CostMatrix& out,
                            std::string& errorMessage);

// 以交互引导方式逐行读取人数、任务数和费用矩阵，出错时给出明确的行列提示。
bool readCostMatrixInteractive(std::istream& in,
                               std::ostream& out,
                               CostMatrix& matrix,
                               std::string& errorMessage);

} // namespace b5
