// 固定时长消除随机影响。先核对办结顺序，再用同刻到达和关门后续办检查规则边界。

// 成员 3 自测：不依赖 Qt，也不依赖成员 1 的界面和成员 4 的数据库实现。
// 构建（仓库根目录，MinGW）：
//   g++ -std=c++17 -Wall -Wextra -Wpedantic -I A3/model -I A3 ^
//       A3/tests/member3_test_simulation.cpp A3/simulation/bank_simulation.cpp ^
//       A3/model/event_list.cpp A3/model/member2_waiting_queue.cpp ^
//       -o A3/tests/member3_test_simulation.exe
// 运行：
//   A3/tests/member3_test_simulation.exe

#include "../simulation/bank_simulation.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <optional>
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

// 判断可选的分钟值是否已经填写且等于期望值；尚未开始或办结时字段为空。
bool hasMinute(const std::optional<int>& value, int expected) {
    return value.has_value() && *value == expected;
}

// 判断两个小数是否在误差范围内相等（浮点数不能直接用 == 比较）。
bool nearlyEqual(double left, double right) {
    return std::fabs(left - right) < 1e-9;
}

a3::Customer makeCustomer(const std::string& name, int arrivalMinute, a3::ServiceType serviceType,
                          std::optional<int> fixedServiceMinutes = std::nullopt) {
    a3::Customer customer;
    customer.name = name;
    customer.arrivalMinute = arrivalMinute;
    customer.serviceType = serviceType;
    customer.fixedServiceMinutes = fixedServiceMinutes;
    return customer;
}

// 默认营业日与窗口数取文档示例（2026-12-01，3 个一般窗口 + 1 个特殊窗口）。
a3::SimulationRequest makeRequest(const std::vector<a3::Customer>& customers,
                                  int generalWindowCount = 3, int specialWindowCount = 1) {
    a3::SimulationRequest request;
    request.businessDate = "2026-12-01";
    request.customers = customers;
    request.config.generalWindowCount = generalWindowCount;
    request.config.specialWindowCount = specialWindowCount;
    return request;
}

bool acceptsRequest(const a3::SimulationRequest& request) {
    std::string error;
    return a3::validateSimulationRequest(request, error);
}

std::string rejectReason(const a3::SimulationRequest& request) {
    std::string error;
    a3::validateSimulationRequest(request, error);
    return error;
}

void testEventListOrdering() {
    a3::EventList events;
    CHECK(events.empty());
    CHECK(events.size() == 0u);
    CHECK(!events.earliestMinute().has_value());
    CHECK(!events.takeEarliest().has_value());

    // 乱序插入：1 分钟两条到达、6 分钟一条到达和一条办结，验证排序键与稳定性。
    events.insertArrival(6, makeCustomer("Zhou", 6, a3::ServiceType::General));
    events.insertArrival(1, makeCustomer("Wang", 1, a3::ServiceType::Special));
    events.insertCompletion(6, makeCustomer("Li", 1, a3::ServiceType::General), 2);
    events.insertArrival(1, makeCustomer("Li", 1, a3::ServiceType::General));

    CHECK(events.size() == 4u);
    CHECK(hasMinute(events.earliestMinute(), 1));

    const std::optional<a3::Event> first = events.takeEarliest();
    CHECK(first.has_value());
    CHECK(first->type == a3::EventType::Arrival);
    CHECK(first->minute == 1);
    CHECK(first->customer.name == "Wang");

    // 同类事件按插入顺序排列：同一分钟先插入的 Wang 先被取出。
    const std::optional<a3::Event> second = events.takeEarliest();
    CHECK(second.has_value());
    CHECK(second->type == a3::EventType::Arrival);
    CHECK(second->customer.name == "Li");

    // 同一分钟办结排在到达之前，即使到达事件先插入。
    const std::optional<a3::Event> third = events.takeEarliest();
    CHECK(third.has_value());
    CHECK(third->type == a3::EventType::Completion);
    CHECK(third->minute == 6);
    CHECK(third->windowNumber == 2);

    const std::optional<a3::Event> fourth = events.takeEarliest();
    CHECK(fourth.has_value());
    CHECK(fourth->type == a3::EventType::Arrival);
    CHECK(fourth->customer.name == "Zhou");

    CHECK(events.empty());
    CHECK(events.size() == 0u);
    CHECK(!events.takeEarliest().has_value());

    events.insertArrival(0, makeCustomer("Reset", 0, a3::ServiceType::General));
    events.clear();
    CHECK(events.empty());
    CHECK(!events.earliestMinute().has_value());
}

// 逆序插入大量事件，验证链表始终按时间升序取出，而不是依赖插入顺序。
void testEventListLargeOutOfOrder() {
    a3::EventList events;
    const int count = 200;
    for (int index = 0; index < count; ++index) {
        const int minute = count - index;
        events.insertArrival(minute, makeCustomer("N", minute, a3::ServiceType::General));
    }
    CHECK(events.size() == static_cast<std::size_t>(count));
    CHECK(hasMinute(events.earliestMinute(), 1));

    int expectedMinute = 1;
    while (const std::optional<a3::Event> event = events.takeEarliest()) {
        CHECK(event->minute == expectedMinute);
        ++expectedMinute;
    }
    CHECK(expectedMinute == count + 1);
}

// 文档第 6 节固定样例：默认 3 个一般窗口 + 1 个特殊窗口时的完整时间表。
void testFixedSample() {
    const std::vector<a3::Customer> customers = {
        makeCustomer("陈晓", 0, a3::ServiceType::General, 5),
        makeCustomer("王宁", 1, a3::ServiceType::Special, 15),
        makeCustomer("李晨", 1, a3::ServiceType::General, 2),
        makeCustomer("周悦", 6, a3::ServiceType::General, 4),
        makeCustomer("赵明", 10, a3::ServiceType::Special, 8),
    };

    a3::SimulationResult result;
    std::string error = "尚未运行";
    CHECK(a3::runBankSimulation(makeRequest(customers), result, error));
    CHECK(error.empty());
    CHECK(result.businessDate == "2026-12-01");
    CHECK(result.records.size() == 5u);

    struct Expected {
        int ticketNumber;
        const char* name;
        a3::ServiceType serviceType;
        int arrivalMinute;
        int startMinute;
        int endMinute;
        int serviceMinutes;
    };
    const Expected expected[5] = {
        {1, "陈晓", a3::ServiceType::General, 0, 0, 5, 5},
        {2, "王宁", a3::ServiceType::Special, 1, 1, 16, 15},
        {3, "李晨", a3::ServiceType::General, 1, 1, 3, 2},
        {4, "周悦", a3::ServiceType::General, 6, 6, 10, 4},
        {5, "赵明", a3::ServiceType::Special, 10, 16, 24, 8},
    };

    int generalCount = 0;
    int generalStayMinutes = 0;
    int specialCount = 0;
    int specialStayMinutes = 0;
    for (int index = 0; index < 5; ++index) {
        const a3::ServiceRecord& record = result.records[static_cast<std::size_t>(index)];
        const Expected& row = expected[index];
        CHECK(record.ticketNumber == row.ticketNumber);
        CHECK(record.name == row.name);
        CHECK(record.serviceType == row.serviceType);
        CHECK(record.arrivalMinute == row.arrivalMinute);
        CHECK(hasMinute(record.startMinute, row.startMinute));
        CHECK(hasMinute(record.endMinute, row.endMinute));
        CHECK(hasMinute(record.serviceMinutes, row.serviceMinutes));

        const int stayMinutes = *record.endMinute - record.arrivalMinute;
        if (record.serviceType == a3::ServiceType::Special) {
            ++specialCount;
            specialStayMinutes += stayMinutes;
        } else {
            ++generalCount;
            generalStayMinutes += stayMinutes;
        }
    }

    // 文档第 6 节统计：一般 (5+2+4)/3 ≈ 3.67 分钟，特殊 (15+14)/2 = 14.50 分钟。
    CHECK(generalCount == 3);
    CHECK(generalStayMinutes == 11);
    CHECK(nearlyEqual(static_cast<double>(generalStayMinutes) / generalCount, 11.0 / 3.0));
    CHECK(specialCount == 2);
    CHECK(specialStayMinutes == 29);
    CHECK(nearlyEqual(static_cast<double>(specialStayMinutes) / specialCount, 14.5));

    // 固定样例重复运行必须得到完全一致的结果，方便大家对照验收。
    a3::SimulationResult repeated;
    CHECK(a3::runBankSimulation(makeRequest(customers), repeated, error));
    CHECK(repeated.records.size() == result.records.size());
    for (std::size_t index = 0; index < result.records.size(); ++index) {
        const a3::ServiceRecord& left = result.records[index];
        const a3::ServiceRecord& right = repeated.records[index];
        CHECK(left.ticketNumber == right.ticketNumber);
        CHECK(left.arrivalMinute == right.arrivalMinute);
        CHECK(left.startMinute == right.startMinute);
        CHECK(left.endMinute == right.endMinute);
        CHECK(left.serviceMinutes == right.serviceMinutes);
    }
}

// 同一分钟既有办结又有到达：先办结释放窗口，再入队，最后叫号。
void testSameMinuteCompletionBeforeArrival() {
    const std::vector<a3::Customer> customers = {
        makeCustomer("A", 0, a3::ServiceType::General, 5),
        makeCustomer("B", 5, a3::ServiceType::General, 5),
    };

    a3::SimulationResult result;
    std::string error;
    CHECK(a3::runBankSimulation(makeRequest(customers, 1, 1), result, error));
    CHECK(result.records.size() == 2u);

    // 1 号窗口第 5 分钟办完 A，同一分钟到达的 B 立即被 1 号窗口叫到，开始时间应为 5 而不是 6。
    CHECK(result.records[0].ticketNumber == 1);
    CHECK(hasMinute(result.records[0].startMinute, 0));
    CHECK(hasMinute(result.records[0].endMinute, 5));
    CHECK(result.records[1].ticketNumber == 2);
    CHECK(hasMinute(result.records[1].startMinute, 5));
    CHECK(hasMinute(result.records[1].endMinute, 10));
}

// 两类窗口同一分钟同时办完，又新到一位一般客户：一般窗口按编号优先接手。
void testGeneralWindowTakesArrivalWhenBothFinish() {
    const std::vector<a3::Customer> customers = {
        makeCustomer("A", 0, a3::ServiceType::General, 3),
        makeCustomer("B", 0, a3::ServiceType::Special, 3),
        makeCustomer("C", 3, a3::ServiceType::General, 2),
    };

    a3::BankSimulation simulation;
    std::string error;
    CHECK(simulation.prepare(makeRequest(customers, 1, 1), error));
    CHECK(simulation.prepared());
    CHECK(!simulation.finished());
    CHECK(simulation.currentMinute() == 0);

    // 第 0 分钟：1 号一般窗口接 A，2 号特殊窗口接 B。
    CHECK(simulation.step(error));
    CHECK(simulation.currentMinute() == 0);
    CHECK(simulation.windows().size() == 2u);
    CHECK(simulation.windows()[0].type == a3::WindowType::General);
    CHECK(simulation.windows()[1].type == a3::WindowType::Special);
    CHECK(simulation.windows()[0].isBusy());
    CHECK(simulation.windows()[1].isBusy());
    CHECK(simulation.windows()[0].currentCustomer->ticketNumber == 1);
    CHECK(simulation.windows()[1].currentCustomer->ticketNumber == 2);
    CHECK(hasMinute(simulation.windowStartMinute(1), 0));
    CHECK(hasMinute(simulation.windowStartMinute(2), 0));
    CHECK(!simulation.windowStartMinute(0).has_value());
    CHECK(!simulation.windowStartMinute(3).has_value());

    // 第 3 分钟：两个窗口同时办结，C 到达后由 1 号一般窗口接手，特殊窗口保持空闲。
    CHECK(simulation.step(error));
    CHECK(simulation.currentMinute() == 3);
    CHECK(simulation.windows()[0].isBusy());
    CHECK(simulation.windows()[0].currentCustomer->ticketNumber == 3);
    CHECK(!simulation.windows()[1].isBusy());
    CHECK(hasMinute(simulation.windowStartMinute(1), 3));
    CHECK(!simulation.windowStartMinute(2).has_value());

    // 第 5 分钟办完后模拟结束，再调用 step 不推进也不报错。
    CHECK(simulation.step(error));
    CHECK(simulation.currentMinute() == 5);
    CHECK(simulation.finished());
    CHECK(!simulation.step(error));
    CHECK(error.empty());
    CHECK(simulation.result().records.size() == 3u);
}

// 特殊窗口正在办一般业务时，先办完手上的客户，再优先叫特殊客户。
void testSpecialWindowPrefersSpecialAfterGeneralService() {
    const std::vector<a3::Customer> customers = {
        makeCustomer("A", 0, a3::ServiceType::General, 5),
        makeCustomer("B", 1, a3::ServiceType::Special, 2),
        makeCustomer("C", 2, a3::ServiceType::Special, 1),
    };

    a3::SimulationResult result;
    std::string error;
    CHECK(a3::runBankSimulation(makeRequest(customers, 0, 1), result, error));
    CHECK(result.records.size() == 3u);

    // 唯一的特殊窗口 0–5 办一般客户 A，5–7 优先办特殊客户 B，7–8 办特殊客户 C。
    CHECK(result.records[0].ticketNumber == 1);
    CHECK(result.records[0].serviceType == a3::ServiceType::General);
    CHECK(hasMinute(result.records[0].startMinute, 0));
    CHECK(hasMinute(result.records[0].endMinute, 5));
    CHECK(result.records[1].ticketNumber == 2);
    CHECK(hasMinute(result.records[1].startMinute, 5));
    CHECK(hasMinute(result.records[1].endMinute, 7));
    CHECK(result.records[2].ticketNumber == 3);
    CHECK(hasMinute(result.records[2].startMinute, 7));
    CHECK(hasMinute(result.records[2].endMinute, 8));
}

// 四位一般客户同时到达：三个一般窗口各接一位，特殊窗口接第四位。
void testFourGeneralArrivalsFillAllWindows() {
    const std::vector<a3::Customer> customers = {
        makeCustomer("G1", 0, a3::ServiceType::General, 5),
        makeCustomer("G2", 0, a3::ServiceType::General, 5),
        makeCustomer("G3", 0, a3::ServiceType::General, 5),
        makeCustomer("G4", 0, a3::ServiceType::General, 5),
    };

    a3::BankSimulation simulation;
    std::string error;
    CHECK(simulation.prepare(makeRequest(customers, 3, 1), error));
    CHECK(simulation.windows().size() == 4u);
    CHECK(simulation.windows()[2].type == a3::WindowType::General);
    CHECK(simulation.windows()[2].number == 3);
    CHECK(simulation.windows()[3].type == a3::WindowType::Special);
    CHECK(simulation.windows()[3].number == 4);

    CHECK(simulation.step(error));
    for (int index = 0; index < 4; ++index) {
        CHECK(simulation.windows()[static_cast<std::size_t>(index)].isBusy());
        CHECK(simulation.windows()[static_cast<std::size_t>(index)].currentCustomer->ticketNumber ==
              index + 1);
    }
    // 一般业务仍按一般业务时长处理，与承接窗口的类型无关。
    CHECK(simulation.windows()[3].currentCustomer->serviceType == a3::ServiceType::General);
}

// 同一分钟到达的客户按客户列表顺序发号，而不是按姓名或其他字段排序。
void testSameMinuteArrivalsKeepListOrder() {
    const std::vector<a3::Customer> customers = {
        makeCustomer("Zed", 4, a3::ServiceType::General, 1),
        makeCustomer("Amy", 4, a3::ServiceType::General, 1),
        makeCustomer("Bob", 4, a3::ServiceType::General, 1),
    };

    a3::SimulationResult result;
    std::string error;
    CHECK(a3::runBankSimulation(makeRequest(customers, 3, 1), result, error));
    CHECK(result.records.size() == 3u);
    CHECK(result.records[0].name == "Zed");
    CHECK(result.records[1].name == "Amy");
    CHECK(result.records[2].name == "Bob");
}

// 空客户列表直接结束：两类人数都为 0，但仍要交付营业日和空记录。
void testEmptyCustomerList() {
    a3::SimulationResult result;
    std::string error = "尚未运行";
    CHECK(a3::runBankSimulation(makeRequest({}), result, error));
    CHECK(error.empty());
    CHECK(result.businessDate == "2026-12-01");
    CHECK(result.records.empty());

    a3::BankSimulation simulation;
    CHECK(simulation.prepare(makeRequest({}), error));
    CHECK(simulation.prepared());
    CHECK(simulation.finished());
    CHECK(simulation.windows().size() == 4u);
    CHECK(!simulation.step(error));
    CHECK(error.empty());
    CHECK(simulation.result().records.empty());
}

// 19:59 到达的客户仍要取号、办完并计入当天，结束时间允许晚于 20:00。
void testArrivalBeforeClosingMayFinishAfterClosing() {
    const std::vector<a3::Customer> customers = {
        makeCustomer("Late", 719, a3::ServiceType::General, 5),
    };

    a3::SimulationResult result;
    std::string error;
    CHECK(a3::runBankSimulation(makeRequest(customers, 1, 1), result, error));
    CHECK(result.records.size() == 1u);
    CHECK(hasMinute(result.records[0].startMinute, 719));
    CHECK(hasMinute(result.records[0].endMinute, 724));
    CHECK(hasMinute(result.records[0].serviceMinutes, 5));
    CHECK(*result.records[0].endMinute > a3::SimulationConfig::businessMinutes);
}

// 启动前校验：营业日、到达时间、指定办理时长与窗口数量。
void testValidation() {
    const std::vector<a3::Customer> oneCustomer = {
        makeCustomer("A", 0, a3::ServiceType::General, 5),
    };
    CHECK(acceptsRequest(makeRequest(oneCustomer)));

    // 营业日必须是 YYYY-MM-DD。
    a3::SimulationRequest badDate = makeRequest(oneCustomer);
    badDate.businessDate = "2026/12/01";
    CHECK(!acceptsRequest(badDate));
    CHECK(!rejectReason(badDate).empty());

    // 到达时间边界：0 与 719 合法，-1 与 720 非法。
    CHECK(acceptsRequest(makeRequest({makeCustomer("Open", 0, a3::ServiceType::General)})));
    CHECK(acceptsRequest(makeRequest({makeCustomer("Last", 719, a3::ServiceType::General)})));
    CHECK(!acceptsRequest(makeRequest({makeCustomer("Early", -1, a3::ServiceType::General)})));
    CHECK(!acceptsRequest(makeRequest({makeCustomer("Late", 720, a3::ServiceType::General)})));

    // 客户姓名不能为空或全为空白，防止绕过录入页直接传入无效姓名。
    CHECK(!acceptsRequest(makeRequest({makeCustomer("", 0, a3::ServiceType::General, 2)})));
    CHECK(!acceptsRequest(makeRequest({makeCustomer("   \t ", 0, a3::ServiceType::General, 2)})));
    CHECK(!rejectReason(makeRequest({makeCustomer("", 0, a3::ServiceType::General, 2)})).empty());

    // 指定办理时长边界：一般 1、5 合法；0、6 非法。
    CHECK(acceptsRequest(makeRequest({makeCustomer("G1", 0, a3::ServiceType::General, 1)})));
    CHECK(acceptsRequest(makeRequest({makeCustomer("G5", 0, a3::ServiceType::General, 5)})));
    CHECK(!acceptsRequest(makeRequest({makeCustomer("G0", 0, a3::ServiceType::General, 0)})));
    CHECK(!acceptsRequest(makeRequest({makeCustomer("G6", 0, a3::ServiceType::General, 6)})));

    // 指定办理时长边界：特殊 1、15 合法；0、16 非法。
    CHECK(acceptsRequest(makeRequest({makeCustomer("S1", 0, a3::ServiceType::Special, 1)})));
    CHECK(acceptsRequest(makeRequest({makeCustomer("S15", 0, a3::ServiceType::Special, 15)})));
    CHECK(!acceptsRequest(makeRequest({makeCustomer("S0", 0, a3::ServiceType::Special, 0)})));
    CHECK(!acceptsRequest(makeRequest({makeCustomer("S16", 0, a3::ServiceType::Special, 16)})));

    // 窗口数量：一般窗口可以为 0，特殊窗口至少为 1，负数与超上限都要拦截。
    CHECK(acceptsRequest(makeRequest(oneCustomer, 0, 1)));
    CHECK(!acceptsRequest(makeRequest(oneCustomer, -1, 1)));
    CHECK(!acceptsRequest(makeRequest(oneCustomer, 3, 0)));
    CHECK(!acceptsRequest(makeRequest(oneCustomer, 3, -1)));
    CHECK(!acceptsRequest(makeRequest(oneCustomer, 1001, 1)));
    CHECK(!acceptsRequest(makeRequest(oneCustomer, 3, 1001)));

    // prepare 校验失败时不能留下半装载状态。
    a3::BankSimulation simulation;
    std::string error;
    CHECK(!simulation.prepare(badDate, error));
    CHECK(!error.empty());
    CHECK(!simulation.prepared());
    CHECK(!simulation.finished());
    CHECK(simulation.windows().empty());
    CHECK(simulation.records().empty());
}

// 未指定办理时长时按业务类型随机生成，范围必须落在 1–5 与 1–15 内且可复现。
void testRandomServiceMinutesStayInRange() {
    std::vector<a3::Customer> customers;
    for (int index = 0; index < 20; ++index) {
        customers.push_back(makeCustomer("G" + std::to_string(index), index,
                                         a3::ServiceType::General));
    }
    for (int index = 0; index < 10; ++index) {
        customers.push_back(makeCustomer("S" + std::to_string(index), index,
                                         a3::ServiceType::Special));
    }

    a3::SimulationRequest request = makeRequest(customers);
    request.randomSeed = 20261201u;

    a3::SimulationResult result;
    std::string error;
    CHECK(a3::runBankSimulation(request, result, error));
    CHECK(result.records.size() == 30u);

    for (std::size_t index = 0; index < result.records.size(); ++index) {
        const a3::ServiceRecord& record = result.records[index];
        // 号码从 1 连续发放，每个人恰好办理一次。
        CHECK(record.ticketNumber == static_cast<int>(index) + 1);
        CHECK(record.startMinute.has_value());
        CHECK(record.endMinute.has_value());
        CHECK(record.serviceMinutes.has_value());
        CHECK(*record.startMinute >= record.arrivalMinute);

        const int upper = record.serviceType == a3::ServiceType::Special ? 15 : 5;
        CHECK(*record.serviceMinutes >= 1);
        CHECK(*record.serviceMinutes <= upper);
        CHECK(*record.endMinute == *record.startMinute + *record.serviceMinutes);
        CHECK(*record.endMinute > *record.startMinute);
    }

    // 相同随机种子重复运行，结果必须一致，方便排查同一次模拟的问题。
    a3::SimulationResult repeated;
    CHECK(a3::runBankSimulation(request, repeated, error));
    CHECK(repeated.records.size() == result.records.size());
    for (std::size_t index = 0; index < result.records.size(); ++index) {
        CHECK(repeated.records[index].startMinute == result.records[index].startMinute);
        CHECK(repeated.records[index].endMinute == result.records[index].endMinute);
        CHECK(repeated.records[index].serviceMinutes == result.records[index].serviceMinutes);
    }
}

// 重新装载同一次模拟时，上一次的窗口、记录和随机状态都要清干净。
void testPrepareResetsPreviousRun() {
    a3::BankSimulation simulation;
    std::string error;
    CHECK(simulation.prepare(makeRequest({makeCustomer("A", 0, a3::ServiceType::General, 3),
                                          makeCustomer("B", 1, a3::ServiceType::Special, 4)}),
                             error));
    while (!simulation.finished()) {
        CHECK(simulation.step(error));
    }
    CHECK(simulation.result().records.size() == 2u);

    a3::SimulationRequest second = makeRequest({makeCustomer("C", 2, a3::ServiceType::Special, 6)},
                                               2, 2);
    second.businessDate = "2026-12-02";
    CHECK(simulation.prepare(second, error));
    CHECK(simulation.records().empty());
    CHECK(simulation.windows().size() == 4u);
    CHECK(simulation.windows()[0].type == a3::WindowType::General);
    CHECK(simulation.windows()[1].type == a3::WindowType::General);
    CHECK(simulation.windows()[2].type == a3::WindowType::Special);
    CHECK(simulation.windows()[2].number == 3);
    CHECK(simulation.windows()[3].number == 4);
    CHECK(simulation.currentMinute() == 0);
    CHECK(!simulation.finished());

    // 第 2 分钟：C 到达，由 3 号特殊窗口接手；第 8 分钟办完才结束。
    CHECK(simulation.step(error));
    CHECK(simulation.currentMinute() == 2);
    CHECK(!simulation.finished());
    CHECK(simulation.step(error));
    CHECK(simulation.currentMinute() == 8);
    CHECK(simulation.finished());
    const a3::SimulationResult result = simulation.result();
    CHECK(result.businessDate == "2026-12-02");
    CHECK(result.records.size() == 1u);
    CHECK(result.records[0].ticketNumber == 1);
    CHECK(hasMinute(result.records[0].startMinute, 2));
    CHECK(hasMinute(result.records[0].endMinute, 8));
}

// 失败的模拟不能改动调用方已有的结果对象。
void testFailureKeepsPreviousResult() {
    a3::SimulationResult result;
    result.businessDate = "保留原值";
    std::string error;
    const a3::SimulationRequest request =
        makeRequest({makeCustomer("Bad", 720, a3::ServiceType::General, 5)});
    CHECK(!a3::runBankSimulation(request, result, error));
    CHECK(!error.empty());
    CHECK(result.businessDate == "保留原值");
    CHECK(result.records.empty());
}

// 未装载时不允许 step，避免页面在 prepare 之前误推进一步。
void testStepBeforePrepareFails() {
    a3::BankSimulation simulation;
    std::string error;
    CHECK(!simulation.step(error));
    CHECK(!error.empty());
    CHECK(!simulation.prepared());
    CHECK(!simulation.finished());
}

} // namespace

int main() {
    testEventListOrdering();
    testEventListLargeOutOfOrder();
    testFixedSample();
    testSameMinuteCompletionBeforeArrival();
    testGeneralWindowTakesArrivalWhenBothFinish();
    testSpecialWindowPrefersSpecialAfterGeneralService();
    testFourGeneralArrivalsFillAllWindows();
    testSameMinuteArrivalsKeepListOrder();
    testEmptyCustomerList();
    testArrivalBeforeClosingMayFinishAfterClosing();
    testValidation();
    testRandomServiceMinutesStayInRange();
    testPrepareResetsPreviousRun();
    testFailureKeepsPreviousResult();
    testStepBeforePrepareFails();

    if (g_failures == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return EXIT_SUCCESS;
    }
    std::cout << g_failures << " CHECK(S) FAILED\n";
    return EXIT_FAILURE;
}
