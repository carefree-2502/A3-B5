#pragma once

#include <optional>
#include <string>

namespace a3 {

enum class ServiceType { General, Special };

inline bool isValidServiceDuration(ServiceType type, double minutes) {
    if (type == ServiceType::General) {
        return minutes >= 1 && minutes <= 5;
    }
    return type == ServiceType::Special && minutes >= 1 && minutes <= 15;
}

struct Customer {
    std::string name;
    double arrivalMinute = 0; // 距当天 08:00 的分钟数，0 至 719.99
    ServiceType serviceType = ServiceType::General;
    int ticketNumber = 0; // 0 表示未取号；入队后从 1 连续编号
    std::optional<double> fixedServiceMinutes; // 未指定时为 nullopt
};

} // namespace a3
