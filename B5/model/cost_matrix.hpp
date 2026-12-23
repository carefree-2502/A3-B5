// 四个人做三项任务，底层只有十二个整数。第二个人的第一项费用从下标 3 读取。
// 沿 at 找到 indexOf。人员决定跳过几整行，任务决定在这一行里向右走几格。

#pragma once

#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace b5 {

// 费用矩阵：使用单个 STL 一维 std::vector 按行主序连续存储二维矩阵，行对应人员，列对应任务。
class CostMatrix {
public:
    CostMatrix() = default;

    CostMatrix(std::size_t personCount, std::size_t taskCount, int initialValue = 0) {
        resize(personCount, taskCount, initialValue);
    }

    // 重新分配矩阵维度并填充初值：先检查乘法溢出并完成新存储分配，再更新维度以提供强异常安全保证。
    // 人数乘任务数决定连续存储区有多长。先用除法判断乘积是否会越界，再分配新空间。
    // 此处重新填满整张表。界面改行列时保留旧格子的工作在控制器里做。
    void resize(std::size_t personCount, std::size_t taskCount, int initialValue = 0) {
        if (personCount > 0 &&
            taskCount > std::numeric_limits<std::size_t>::max() / personCount) {
            throw std::overflow_error("费用矩阵尺寸溢出");
        }
        const std::size_t totalSize = personCount * taskCount;
        std::vector<int> newData(totalSize, initialValue);
        data_ = std::move(newData);
        rows_ = personCount;
        cols_ = taskCount;
    }

    std::size_t rows() const noexcept {
        return rows_;
    }

    std::size_t cols() const noexcept {
        return cols_;
    }

    std::size_t size() const noexcept {
        return data_.size();
    }

    bool empty() const noexcept {
        return rows_ == 0 || cols_ == 0;
    }

    // 计算 (person, task) 在一维连续存储中的行主序偏移下标。
    // 每行有任务数这么多格，先跳过完整的人员行，再向右走任务下标那么多格。
    // 行、列要分别检查。三列矩阵的第一行第 4 格即使算出合法偏移，也已经串到第二行了。
    std::size_t indexOf(std::size_t person, std::size_t task) const {
        if (person >= rows_ || task >= cols_) {
            throw std::out_of_range("费用矩阵下标越界");
        }
        return person * cols_ + task;
    }

    int& at(std::size_t person, std::size_t task) {
        return data_[indexOf(person, task)];
    }

    int at(std::size_t person, std::size_t task) const {
        return data_[indexOf(person, task)];
    }

    // 暴露只读一维底层存储，便于调试和单元测试验证连续布局。
    const std::vector<int>& rawData() const noexcept {
        return data_;
    }

private:
    std::size_t rows_ = 0;
    std::size_t cols_ = 0;
    std::vector<int> data_;
};

} // namespace b5
