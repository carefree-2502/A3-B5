// 同一个人先是待录入客户，到达后才有号码。时间用从早上八点开始的分钟数，0 本身有效。

#pragma once

#include <optional>
#include <string>

namespace a3 {

enum class ServiceType { General, Special };

// 名单里的一行先记录来办什么、什么时候来。模拟器真正处理到达事件，队列才给这人发号。
// 第 0 分钟就是八点，票号 0 代表尚未取号。时长留空和指定 0 分钟也有区别。
struct Customer {
    std::string name;
    int arrivalMinute = 0; // 距当天 08:00 的分钟数，0–719
    ServiceType serviceType = ServiceType::General;
    int ticketNumber = 0; // 0 表示未取号；入队后从 1 连续编号
    std::optional<int> fixedServiceMinutes; // 未指定时为 nullopt
};

} // namespace a3
