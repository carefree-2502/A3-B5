#pragma once

#include "customer.hpp"

#include <optional>
#include <string>

namespace a3 {
struct ServiceRecord {
    std::string businessDate;
    int ticketNumber = 0;
    std::string name;
    ServiceType serviceType = ServiceType::General;
    int arrivalMinute = 0;
    std::optional<int> startMinute;
    std::optional<int> endMinute;
    std::optional<int> serviceMinutes;
};

} // namespace a3
