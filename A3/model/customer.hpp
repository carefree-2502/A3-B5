#pragma once

#include <optional>
#include <string>

namespace a3 {

enum class ServiceType { General, Special };

struct Customer {
    std::string name;
    int arrivalMinute = 0; // 距当天 08:00 的分钟数，0–719
    ServiceType serviceType = ServiceType::General;
    int ticketNumber = 0; // 0 表示未取号；入队后从 1 连续编号
    std::optional<int> fixedServiceMinutes; // 未指定时为 nullopt
};

} // namespace a3
