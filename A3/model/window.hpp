#pragma once

#include "customer.hpp"

#include <cmath>
#include <optional>

namespace a3 {

enum class WindowType { General, Special };

struct SimulationConfig {
    static constexpr int openingHour = 8;
    static constexpr int businessMinutes = 12 * 60;
    static constexpr int timeTicksPerMinute = 100;
    int generalWindowCount = 3; // >= 0
    int specialWindowCount = 1; // >= 1
};

inline bool isOnSimulationTick(double minutes) {
    const double ticks = minutes * SimulationConfig::timeTicksPerMinute;
    return std::isfinite(ticks) && std::abs(ticks - std::round(ticks)) <= 1e-8;
}

struct Window {
    int number = 0; // 创建时分配唯一的正整数编号
    WindowType type = WindowType::General;
    std::optional<Customer> currentCustomer;
    bool isBusy() const { return currentCustomer.has_value(); }
};

} // namespace a3
