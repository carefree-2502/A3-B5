# B5 最佳任务分配方案

本目录用于组织 C++ 项目文件。源码文件只标明职责，具体实现留待编写。

| 目录 | 主要文件 | 职责 |
| --- | --- | --- |
| `app/` | `main.cpp` | 程序入口，串接输入、求解和输出。 |
| `model/` | `cost_matrix.hpp`、`assignment_result.hpp` | 用嵌套的 `std::vector` 表示费用矩阵，另定义保存分配方案和最小总费用的结果结构。 |
| `input/` | `cost_input.hpp`、`cost_input.cpp` | 读取人数、任务数和费用矩阵，检查 `n >= m` 以及矩阵行列数。 |
| `solver/` | `assignment_solver.hpp`、`assignment_solver.cpp` | 搜索状态空间树。每层处理一项任务，从尚未分配的人中选择，全部任务分配后比较总费用。 |
| `output/` | `assignment_output.hpp`、`assignment_output.cpp` | 显示每项任务对应的人员编号及最小总费用。 |
| `data/` | `assignment.txt` | 存放供读取和手工验算的费用样例。 |

## 样例数据

`data/assignment.txt` 首行是人数 `n` 和任务数 `m`，接下来有 `n` 行，每行 `m` 个费用。第 `i` 行第 `j` 列表示人员 `i` 完成任务 `j` 的费用。样例中有 4 人、3 项任务。

样例的最低总费用为 9。任务 1 分给人员 2，任务 2 分给人员 1，任务 3 分给人员 3。
