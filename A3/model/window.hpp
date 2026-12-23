// 窗口决定能叫哪类客户，当前客户决定它是否空闲。办结时要释放占用，之后才能再次叫号。

#pragma once

#include "customer.hpp"

#include <optional>

namespace a3 {

enum class WindowType { General, Special };

// 一个一般窗口只能接一般业务，特殊窗口在特殊队空时可以帮忙。
// 默认开三个一般窗和一个特殊窗。试着多开一个特殊窗，赵明就不用等王宁了。
struct SimulationConfig {
    static constexpr int openingHour = 8;
    static constexpr int businessMinutes = 12 * 60;
    int generalWindowCount = 3; // >= 0
    int specialWindowCount = 1; // >= 1
};

struct Window {
    int number = 0; // 创建时分配唯一的正整数编号
    WindowType type = WindowType::General;
    std::optional<Customer> currentCustomer;
    bool isBusy() const { return currentCustomer.has_value(); }
};

} // namespace a3
