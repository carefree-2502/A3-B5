// 用营业日和号码定位客户。到达、开始、结束三个时刻把逗留拆成排队和办理两段。
// 尚未发生的时间留空，避免把缺失误读成 08:00。保存前再检查记录是否已经办结。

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
