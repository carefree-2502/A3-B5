// 直接构造办理记录核算分类人数与平均值。没有数据库参与，便于定位时间计算错误。

// 这是成员 4 的纯 C++ 核心自测：验证办理记录校验与每日统计

#include "../statistics/daily_statistics.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool passed, const char* expression, int line) {
    if (!passed) {
        ++g_failures;
        std::cerr << "FAIL line " << line << ": " << expression << '\n';
    }
}

#define CHECK(expression) check((expression), #expression, __LINE__)

// 判断两个小数是否在误差范围内相等（浮点数不能直接用 == 比较）。
bool nearlyEqual(double a, double b) {
    return std::fabs(a - b) < 1e-9;
}

// 构造一条已办结的测试记录，方便在下面各测试函数里复用。
a3::ServiceRecord makeRecord(const std::string& date, int ticket, const std::string& name,
                             a3::ServiceType type, int arrival, int start, int end) {
    a3::ServiceRecord rec;
    rec.businessDate = date;
    rec.ticketNumber = ticket;
    rec.name = name;
    rec.serviceType = type;
    rec.arrivalMinute = arrival;
    rec.startMinute = start;
    rec.endMinute = end;
    rec.serviceMinutes = end - start;
    return rec;
}

// 验收场景 1：文档第 6 节固定样例（一般平均 11/3 ≈ 3.67，特殊平均 14.50）。
void testFixedAcceptanceSample() {
    const std::vector<a3::ServiceRecord> records = {
        makeRecord("2026-12-01", 1, "anon", a3::ServiceType::General, 0, 0, 5),
        makeRecord("2026-12-01", 2, "tomori", a3::ServiceType::Special, 1, 1, 16),
        makeRecord("2026-12-01", 3, "soyo", a3::ServiceType::General, 1, 1, 3),
        makeRecord("2026-12-01", 4, "taki", a3::ServiceType::General, 6, 6, 10),
        makeRecord("2026-12-01", 5, "rana", a3::ServiceType::Special, 10, 16, 24),
    };

    std::string err;
    for (const auto& rec : records) {
        CHECK(a3::validateCompletedRecord(rec, err));
        CHECK(err.empty());
    }

    const a3::DailyStatistics stats = a3::computeDailyStatistics(records, "2026-12-01");
    CHECK(stats.businessDate == "2026-12-01");
    CHECK(stats.general.count == 3);
    CHECK(stats.general.totalStayMinutes == 11);
    CHECK(stats.general.averageStayMinutes.has_value());
    CHECK(nearlyEqual(*stats.general.averageStayMinutes, 11.0 / 3.0));

    CHECK(stats.special.count == 2);
    CHECK(stats.special.totalStayMinutes == 29);
    CHECK(stats.special.averageStayMinutes.has_value());
    CHECK(nearlyEqual(*stats.special.averageStayMinutes, 14.5));
}

// 验收场景 2：空记录、某类人数为 0 时平均逗留为空，且不会混入其他营业日。
void testEmptyAndDateFiltering() {
    const a3::DailyStatistics emptyStats = a3::computeDailyStatistics({}, "2026-12-01");
    CHECK(emptyStats.general.count == 0);
    CHECK(!emptyStats.general.averageStayMinutes.has_value());
    CHECK(emptyStats.special.count == 0);
    CHECK(!emptyStats.special.averageStayMinutes.has_value());

    const std::vector<a3::ServiceRecord> mixed = {
        makeRecord("2026-12-01", 1, "anon", a3::ServiceType::General, 0, 0, 5),
        makeRecord("2026-12-02", 1, "soyo", a3::ServiceType::Special, 1, 1, 16),
    };
    const a3::DailyStatistics day1 = a3::computeDailyStatistics(mixed, "2026-12-01");
    CHECK(day1.general.count == 1);
    CHECK(nearlyEqual(*day1.general.averageStayMinutes, 5.0));
    CHECK(day1.special.count == 0);
    CHECK(!day1.special.averageStayMinutes.has_value());
}

// 验收场景 3：19:59（719 分钟）到达、20:00 后办完仍合法并计入当天统计。
void testAfterClosingCompletion() {
    const a3::ServiceRecord rec =
        makeRecord("2026-12-01", 1, "taki", a3::ServiceType::General, 719, 720, 725);
    std::string err;
    CHECK(a3::validateCompletedRecord(rec, err));

    const a3::DailyStatistics stats = a3::computeDailyStatistics({rec}, "2026-12-01");
    CHECK(stats.general.count == 1);
    CHECK(nearlyEqual(*stats.general.averageStayMinutes, 6.0));
}

// 验收场景 4：缺时间、时长为 0、超业务时长上限、到达超 719 等非法记录必须拦截。
void testInvalidRecordRejection() {
    std::string err;

    // 未办结（缺少结束时间）
    a3::ServiceRecord incomplete =
        makeRecord("2026-12-01", 1, "anon", a3::ServiceType::General, 0, 0, 5);
    incomplete.endMinute.reset();
    CHECK(!a3::validateCompletedRecord(incomplete, err));
    CHECK(!err.empty());

    // 开始与结束时间相同（办理时长为 0）
    a3::ServiceRecord zeroDuration =
        makeRecord("2026-12-01", 2, "tomori", a3::ServiceType::General, 1, 2, 2);
    CHECK(!a3::validateCompletedRecord(zeroDuration, err));

    // 把 8 分钟的特殊业务改成一般业务（超过一般业务 5 分钟上限）
    a3::ServiceRecord wrongType =
        makeRecord("2026-12-01", 5, "soyo", a3::ServiceType::General, 10, 16, 24);
    CHECK(!a3::validateCompletedRecord(wrongType, err));

    // 20:00（720 分钟）到达属于关门后，不合法
    a3::ServiceRecord lateArrival =
        makeRecord("2026-12-01", 6, "taki", a3::ServiceType::General, 720, 720, 722);
    CHECK(!a3::validateCompletedRecord(lateArrival, err));

    // 办理时长与起止时间不匹配
    a3::ServiceRecord mismatch =
        makeRecord("2026-12-01", 7, "rana", a3::ServiceType::Special, 1, 1, 10);
    mismatch.serviceMinutes = 5;
    CHECK(!a3::validateCompletedRecord(mismatch, err));
}

} // namespace

int main() {
    testFixedAcceptanceSample();
    testEmptyAndDateFiltering();
    testAfterClosingCompletion();
    testInvalidRecordRejection();

    if (g_failures == 0) {
        std::cout << "ALL MEMBER 4 CORE TESTS PASSED\n";
        return EXIT_SUCCESS;
    }
    std::cout << g_failures << " CHECK(S) FAILED\n";
    return EXIT_FAILURE;
}
