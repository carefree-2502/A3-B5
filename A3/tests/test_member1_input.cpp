// 关键断言是导入失败后旧名单仍在。坏数据要放在合法行后面，才能检查是否出现半份结果。

// 成员 1 客户录入模块自测：验证单条校验、三列/四列 CSV 导入、失败回滚与随机生成。

#include "../input/customer_input.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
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

a3::Customer makeCustomer(const std::string& name, int arrival, a3::ServiceType type,
                          std::optional<int> fixedMinutes = std::nullopt) {
    a3::Customer customer;
    customer.name = name;
    customer.arrivalMinute = arrival;
    customer.serviceType = type;
    customer.fixedServiceMinutes = fixedMinutes;
    return customer;
}

void testValidateCustomer() {
    std::string error = "初始错误";

    // 合法边界：到达时间 0 与 719、一般时长 1/5、特殊时长 1/15 以及未指定时长。
    CHECK(a3::validateCustomer(makeCustomer("陈晓", 0, a3::ServiceType::General), error));
    CHECK(error.empty());
    CHECK(a3::validateCustomer(makeCustomer("王宁", 719, a3::ServiceType::Special), error));
    CHECK(a3::validateCustomer(makeCustomer("甲", 10, a3::ServiceType::General, 1), error));
    CHECK(a3::validateCustomer(makeCustomer("乙", 10, a3::ServiceType::General, 5), error));
    CHECK(a3::validateCustomer(makeCustomer("丙", 10, a3::ServiceType::Special, 1), error));
    CHECK(a3::validateCustomer(makeCustomer("丁", 10, a3::ServiceType::Special, 15), error));

    // 非法姓名与到达时间。
    CHECK(!a3::validateCustomer(makeCustomer("", 0, a3::ServiceType::General), error));
    CHECK(!error.empty());
    CHECK(!a3::validateCustomer(makeCustomer("  \t ", 0, a3::ServiceType::General), error));
    CHECK(!a3::validateCustomer(makeCustomer("陈晓", -1, a3::ServiceType::General), error));
    CHECK(!a3::validateCustomer(makeCustomer("陈晓", 720, a3::ServiceType::General), error));

    // 非法业务类型与指定办理时长。
    CHECK(!a3::validateCustomer(
        makeCustomer("陈晓", 0, static_cast<a3::ServiceType>(99)), error));
    CHECK(!a3::validateCustomer(makeCustomer("陈晓", 0, a3::ServiceType::General, 0), error));
    CHECK(!a3::validateCustomer(makeCustomer("陈晓", 0, a3::ServiceType::General, -1), error));
    CHECK(!a3::validateCustomer(makeCustomer("陈晓", 0, a3::ServiceType::General, 6), error));
    CHECK(!a3::validateCustomer(makeCustomer("王宁", 0, a3::ServiceType::Special, 0), error));
    CHECK(!a3::validateCustomer(makeCustomer("王宁", 0, a3::ServiceType::Special, 16), error));
}

void testImportOfficialSampleCsv() {
    std::ifstream file("A3/data/customers.csv");
    CHECK(file.is_open());
    if (!file.is_open()) {
        return;
    }

    std::vector<a3::Customer> customers;
    std::string error;
    CHECK(a3::importCustomersCsv(file, customers, error));
    CHECK(error.empty());
    CHECK(customers.size() == 5u);
    if (customers.size() != 5u) {
        return;
    }

    CHECK(customers[0].name == "陈晓" && customers[0].arrivalMinute == 0 &&
          customers[0].serviceType == a3::ServiceType::General &&
          customers[0].fixedServiceMinutes == std::optional<int>(5));
    CHECK(customers[1].name == "王宁" && customers[1].arrivalMinute == 1 &&
          customers[1].serviceType == a3::ServiceType::Special &&
          customers[1].fixedServiceMinutes == std::optional<int>(15));
    CHECK(customers[2].name == "李晨" && customers[2].arrivalMinute == 1 &&
          customers[2].serviceType == a3::ServiceType::General &&
          customers[2].fixedServiceMinutes == std::optional<int>(2));
    CHECK(customers[3].name == "周悦" && customers[3].arrivalMinute == 6 &&
          customers[3].serviceType == a3::ServiceType::General &&
          customers[3].fixedServiceMinutes == std::optional<int>(4));
    CHECK(customers[4].name == "赵明" && customers[4].arrivalMinute == 10 &&
          customers[4].serviceType == a3::ServiceType::Special &&
          customers[4].fixedServiceMinutes == std::optional<int>(8));
    for (const a3::Customer& customer : customers) {
        CHECK(customer.ticketNumber == 0);
    }
}

void testImportThreeColumnAndQuotes() {
    // 含 UTF-8 BOM、带逗号的引号姓名与双引号转义。
    std::istringstream input(
        "\xef\xbb\xbfname,arrival_minute,service_type\n"
        "\"张, 伟\",0,general\n"
        "\"林\"\"晓\"\"\",719,special\n");
    std::vector<a3::Customer> customers;
    std::string error;
    CHECK(a3::importCustomersCsv(input, customers, error));
    CHECK(error.empty());
    CHECK(customers.size() == 2u);
    if (customers.size() == 2u) {
        CHECK(customers[0].name == "张, 伟");
        CHECK(customers[0].arrivalMinute == 0);
        CHECK(customers[0].serviceType == a3::ServiceType::General);
        CHECK(!customers[0].fixedServiceMinutes.has_value());

        CHECK(customers[1].name == "林\"晓\"");
        CHECK(customers[1].arrivalMinute == 719);
        CHECK(customers[1].serviceType == a3::ServiceType::Special);
        CHECK(!customers[1].fixedServiceMinutes.has_value());
    }
}

void testImportFailuresPreserveExistingList() {
    const std::vector<a3::Customer> original = {
        makeCustomer("保留客户", 5, a3::ServiceType::General, 3),
    };

    const std::vector<std::pair<std::string, std::string>> badCases = {
        {"", "表头"},
        {"wrong,header,only\n陈晓,0,general\n", "第 1 行"},
        {"name,arrival_minute,service_type,service_minutes\n陈晓,0,general,\n", "第 2 行"},
        {"name,arrival_minute,service_type,service_minutes\n陈晓,0,general,0\n", "第 2 行"},
        {"name,arrival_minute,service_type,service_minutes\n陈晓,0,general,-1\n", "第 2 行"},
        {"name,arrival_minute,service_type,service_minutes\n陈晓,0,general,1.5\n", "第 2 行"},
        {"name,arrival_minute,service_type,service_minutes\n陈晓,0,general,6\n", "第 2 行"},
        {"name,arrival_minute,service_type,service_minutes\n王宁,1,special,16\n", "第 2 行"},
        {"name,arrival_minute,service_type\n陈晓,0,general\n,1,general\n", "第 3 行"},
        {"name,arrival_minute,service_type\n陈晓,0,general\n王宁,720,special\n", "第 3 行"},
        {"name,arrival_minute,service_type\n陈晓,0,vip\n", "第 2 行"},
        {"name,arrival_minute,service_type\n陈晓,0\n", "第 2 行"},
    };

    for (const auto& [csvText, expectedHint] : badCases) {
        std::vector<a3::Customer> customers = original;
        std::istringstream input(csvText);
        std::string error;
        CHECK(!a3::importCustomersCsv(input, customers, error));
        CHECK(error.find(expectedHint) != std::string::npos);
        // 整次导入失败时，原客户列表必须原样保留。
        CHECK(customers.size() == 1u && customers[0].name == "保留客户" &&
              customers[0].arrivalMinute == 5 &&
              customers[0].fixedServiceMinutes == std::optional<int>(3));
    }
}

void testGenerateCustomers() {
    std::vector<a3::Customer> customers = {makeCustomer("原客户", 1, a3::ServiceType::General)};
    std::string error;

    CHECK(!a3::generateCustomers(0, customers, error));
    CHECK(!error.empty());
    CHECK(customers.size() == 1u && customers[0].name == "原客户");

    CHECK(!a3::generateCustomers(-5, customers, error));
    CHECK(customers.size() == 1u && customers[0].name == "原客户");

    CHECK(a3::generateCustomers(20, customers, error));
    CHECK(error.empty());
    CHECK(customers.size() == 20u);
    for (const a3::Customer& customer : customers) {
        std::string validateError;
        CHECK(a3::validateCustomer(customer, validateError));
        CHECK(customer.ticketNumber == 0);
        CHECK(!customer.fixedServiceMinutes.has_value());
    }
}

} // namespace

int main() {
    testValidateCustomer();
    testImportOfficialSampleCsv();
    testImportThreeColumnAndQuotes();
    testImportFailuresPreserveExistingList();
    testGenerateCustomers();

    if (g_failures == 0) {
        std::cout << "A3 成员 1 客户录入自测全部通过。\n";
        return EXIT_SUCCESS;
    }
    std::cout << g_failures << " CHECK(S) FAILED\n";
    return EXIT_FAILURE;
}
