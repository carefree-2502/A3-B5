// 样例 005 等 6 分钟再办 8 分钟，所以他对特殊业务的逗留总数贡献 14 分钟。
// 实现细节见同目录 daily_statistics.cpp。

#pragma once

#include "../model/record.hpp"

#include <optional>
#include <string>
#include <vector>

namespace a3 {

// 单类业务（一般或特殊）的当日统计结果。
struct CategoryStatistics {
    int count = 0;                            // 已办理人数
    int totalStayMinutes = 0;                 // 逗留时间总计（分钟）
    std::optional<double> averageStayMinutes; // 平均逗留时间；人数为 0 时为空
};

// 某一营业日的整体统计结果。
struct DailyStatistics {
    std::string businessDate;   // 所属营业日，格式为 YYYY-MM-DD
    CategoryStatistics general; // 一般业务统计
    CategoryStatistics special; // 特殊业务统计
};

// 判断办理时长是否符合对应业务范围（一般 1–5 分钟，特殊 1–15 分钟）。
bool isValidServiceDuration(ServiceType type, int minutes);

// 校验一条已办结记录的字段与时间关系是否合法；不合法时通过 errorMessage 返回中文原因。
bool validateCompletedRecord(const ServiceRecord& record, std::string& errorMessage);

// 统计一般与特殊两类客户的办理人数及平均逗留时间。
// 当 businessDate 非空时，仅统计该营业日下的记录。
DailyStatistics computeDailyStatistics(const std::vector<ServiceRecord>& records,
                                       const std::string& businessDate = "");

} // namespace a3
