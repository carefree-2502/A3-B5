// 用连续发号和窗口调用顺序检查两条队列。重点试空队出队、最后一人离开、清空后再发号。

// 成员 2 自测：不依赖 Qt，也不依赖成员 3、4 的实现。
// 构建（仓库根目录，MinGW）：
//   g++ -std=c++17 -Wall -Wextra -Wpedantic -I A3/model ^
//       A3/tests/member2_test_waiting_queue.cpp A3/model/member2_waiting_queue.cpp ^
//       -o A3/tests/member2_test_waiting_queue.exe
// 运行：
//   A3/tests/member2_test_waiting_queue.exe

#include "member2_waiting_queue.hpp"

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

a3::Customer makeCustomer(const std::string& name, int arrivalMinute, a3::ServiceType type) {
    a3::Customer customer;
    customer.name = name;
    customer.arrivalMinute = arrivalMinute;
    customer.serviceType = type;
    return customer;
}

// 文档第 4 节的验收场景：001 一般、002 特殊、003 一般。
void testAcceptanceScenario() {
    a3::WaitingQueue queue;
    const a3::Customer first =
        queue.enqueue(makeCustomer("Chen", 0, a3::ServiceType::General));
    const a3::Customer second =
        queue.enqueue(makeCustomer("Wang", 1, a3::ServiceType::Special));
    const a3::Customer third =
        queue.enqueue(makeCustomer("Li", 1, a3::ServiceType::General));

    CHECK(first.ticketNumber == 1);
    CHECK(second.ticketNumber == 2);
    CHECK(third.ticketNumber == 3);

    const auto calledByGeneral = queue.callNext(a3::WindowType::General);
    CHECK(calledByGeneral.has_value());
    CHECK(calledByGeneral->ticketNumber == 1);
    CHECK(calledByGeneral->name == "Chen");

    const auto specialFirst = queue.callNext(a3::WindowType::Special);
    CHECK(specialFirst.has_value());
    CHECK(specialFirst->ticketNumber == 2);
    CHECK(specialFirst->name == "Wang");

    const auto specialSecond = queue.callNext(a3::WindowType::Special);
    CHECK(specialSecond.has_value());
    CHECK(specialSecond->ticketNumber == 3);
    CHECK(specialSecond->name == "Li");

    CHECK(!queue.callNext(a3::WindowType::Special).has_value());
    CHECK(!queue.callNext(a3::WindowType::General).has_value());
    CHECK(queue.generalCustomers().empty());
    CHECK(queue.specialCustomers().empty());
}

void testFifoWithinType() {
    a3::WaitingQueue queue;
    queue.enqueue(makeCustomer("G1", 0, a3::ServiceType::General));
    queue.enqueue(makeCustomer("G2", 1, a3::ServiceType::General));
    queue.enqueue(makeCustomer("G3", 2, a3::ServiceType::General));

    const std::vector<a3::Customer> snapshot = queue.generalCustomers();
    CHECK(snapshot.size() == 3);
    CHECK(snapshot[0].name == "G1");
    CHECK(snapshot[1].name == "G2");
    CHECK(snapshot[2].name == "G3");
    CHECK(snapshot[0].ticketNumber == 1);

    const auto one = queue.callNext(a3::WindowType::General);
    const auto two = queue.callNext(a3::WindowType::General);
    const auto three = queue.callNext(a3::WindowType::General);
    CHECK(one && one->name == "G1");
    CHECK(two && two->name == "G2");
    CHECK(three && three->name == "G3");
    CHECK(!queue.callNext(a3::WindowType::General).has_value());
}

void testGeneralWindowIgnoresSpecialQueue() {
    a3::WaitingQueue queue;
    queue.enqueue(makeCustomer("S1", 0, a3::ServiceType::Special));

    CHECK(!queue.callNext(a3::WindowType::General).has_value());
    CHECK(queue.specialCustomers().size() == 1);
    CHECK(queue.specialCustomers()[0].ticketNumber == 1);

    const auto called = queue.callNext(a3::WindowType::Special);
    CHECK(called.has_value());
    CHECK(called->ticketNumber == 1);
    CHECK(called->serviceType == a3::ServiceType::Special);
}

void testSpecialWindowFallsBackToGeneral() {
    a3::WaitingQueue queue;
    queue.enqueue(makeCustomer("G1", 0, a3::ServiceType::General));

    const auto called = queue.callNext(a3::WindowType::Special);
    CHECK(called.has_value());
    CHECK(called->name == "G1");
    CHECK(called->ticketNumber == 1);
    CHECK(called->serviceType == a3::ServiceType::General); // 业务类型不变
    CHECK(queue.generalCustomers().empty());
    CHECK(queue.specialCustomers().empty());
}

void testEmptyCallDoesNotConsumeTicket() {
    a3::WaitingQueue queue;
    CHECK(!queue.callNext(a3::WindowType::General).has_value());
    CHECK(!queue.callNext(a3::WindowType::Special).has_value());
    CHECK(!queue.callNext(a3::WindowType::General).has_value());

    const a3::Customer numbered = queue.enqueue(makeCustomer("A", 0, a3::ServiceType::General));
    CHECK(numbered.ticketNumber == 1);
}

void testClearResetsQueueAndNumbering() {
    a3::WaitingQueue queue;
    queue.enqueue(makeCustomer("G1", 0, a3::ServiceType::General));
    queue.enqueue(makeCustomer("S1", 1, a3::ServiceType::Special));

    queue.clear();
    CHECK(queue.generalCustomers().empty());
    CHECK(queue.specialCustomers().empty());

    const a3::Customer afterClear = queue.enqueue(makeCustomer("G2", 2, a3::ServiceType::General));
    CHECK(afterClear.ticketNumber == 1);

    queue.clear(); // 空队列上清空也必须安全
    const a3::Customer afterSecondClear =
        queue.enqueue(makeCustomer("S2", 3, a3::ServiceType::Special));
    CHECK(afterSecondClear.ticketNumber == 1);
}

void testNumberingSharedAcrossTypes() {
    a3::WaitingQueue queue;
    CHECK(queue.enqueue(makeCustomer("G1", 0, a3::ServiceType::General)).ticketNumber == 1);
    CHECK(queue.enqueue(makeCustomer("S1", 1, a3::ServiceType::Special)).ticketNumber == 2);
    CHECK(queue.enqueue(makeCustomer("G2", 2, a3::ServiceType::General)).ticketNumber == 3);
    CHECK(queue.enqueue(makeCustomer("S2", 3, a3::ServiceType::Special)).ticketNumber == 4);

    const std::vector<a3::Customer> general = queue.generalCustomers();
    const std::vector<a3::Customer> special = queue.specialCustomers();
    CHECK(general.size() == 2);
    CHECK(special.size() == 2);
    CHECK(general[0].ticketNumber == 1);
    CHECK(general[1].ticketNumber == 3);
    CHECK(special[0].ticketNumber == 2);
    CHECK(special[1].ticketNumber == 4);
}

void testCustomerFieldsPreserved() {
    a3::WaitingQueue queue;

    a3::Customer general = makeCustomer("Chen", 6, a3::ServiceType::General);
    general.fixedServiceMinutes = 5;
    a3::Customer special = makeCustomer("Wang", 10, a3::ServiceType::Special);
    special.fixedServiceMinutes = 15;

    const a3::Customer queuedGeneral = queue.enqueue(general);
    const a3::Customer queuedSpecial = queue.enqueue(special);

    CHECK(queuedGeneral.arrivalMinute == 6);
    CHECK(queuedGeneral.serviceType == a3::ServiceType::General);
    CHECK(queuedGeneral.fixedServiceMinutes.has_value());
    CHECK(queuedGeneral.fixedServiceMinutes.value() == 5);
    CHECK(queuedSpecial.arrivalMinute == 10);
    CHECK(queuedSpecial.fixedServiceMinutes.value() == 15);

    CHECK(queue.generalCustomers()[0].fixedServiceMinutes.value() == 5);
    CHECK(queue.specialCustomers()[0].fixedServiceMinutes.value() == 15);

    const auto called = queue.callNext(a3::WindowType::Special);
    CHECK(called.has_value());
    CHECK(called->fixedServiceMinutes.value() == 15);
    CHECK(called->name == "Wang");

    const auto calledGeneral = queue.callNext(a3::WindowType::General);
    CHECK(calledGeneral.has_value());
    CHECK(calledGeneral->fixedServiceMinutes.value() == 5);
}

void testSnapshotDoesNotChangeQueue() {
    a3::WaitingQueue queue;
    queue.enqueue(makeCustomer("G1", 0, a3::ServiceType::General));
    queue.enqueue(makeCustomer("G2", 1, a3::ServiceType::General));
    queue.enqueue(makeCustomer("G3", 2, a3::ServiceType::General));

    const std::vector<a3::Customer> before = queue.generalCustomers();
    CHECK(before.size() == 3);

    queue.generalCustomers(); // 多读几次也不应影响队列
    queue.specialCustomers();

    const auto called = queue.callNext(a3::WindowType::General);
    CHECK(called && called->name == "G1");

    const std::vector<a3::Customer> after = queue.generalCustomers();
    CHECK(after.size() == 2);
    CHECK(after[0].name == "G2");
    CHECK(after[1].name == "G3");
}

// 号码超过 999 时整数值仍要正确（三位补零由界面负责）。
void testLargeTicketNumbers() {
    a3::WaitingQueue queue;
    a3::Customer last;
    for (int i = 0; i < 1000; ++i) {
        last = queue.enqueue(makeCustomer("N", 0, a3::ServiceType::General));
    }
    CHECK(last.ticketNumber == 1000);
    CHECK(queue.generalCustomers().size() == 1000);

    const auto first = queue.callNext(a3::WindowType::General);
    CHECK(first.has_value());
    CHECK(first->ticketNumber == 1);
    CHECK(queue.generalCustomers().size() == 999);

    queue.clear();
    CHECK(queue.enqueue(makeCustomer("Reset", 0, a3::ServiceType::General)).ticketNumber == 1);
}

} // namespace

int main() {
    testAcceptanceScenario();
    testFifoWithinType();
    testGeneralWindowIgnoresSpecialQueue();
    testSpecialWindowFallsBackToGeneral();
    testEmptyCallDoesNotConsumeTicket();
    testClearResetsQueueAndNumbering();
    testNumberingSharedAcrossTypes();
    testCustomerFieldsPreserved();
    testSnapshotDoesNotChangeQueue();
    testLargeTicketNumbers();

    if (g_failures == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return EXIT_SUCCESS;
    }
    std::cout << g_failures << " CHECK(S) FAILED\n";
    return EXIT_FAILURE;
}
