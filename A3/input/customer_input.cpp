// 手工添加、读文件、随机生成，最终都要得到一批能送进模拟器的 Customer。

#include "customer_input.hpp"

#include "../model/window.hpp"

#include <charconv>
#include <istream>
#include <random>
#include <string_view>
#include <utility>

namespace a3 {
namespace {

std::string_view trim(std::string_view value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }
    return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}

// 既检查转换结果也检查是否读到结尾，避免把输入里的 3abc 当成 3。
// 先去掉两端空白，再让转换函数告诉我们停在哪里。数字 3 后面还有 abc 时，只读成功了前半段。
// 既要错误码正常，又要指针抵达末尾，这两个条件缺一不可。
bool parseInt(std::string_view field, int& value) {
    field = trim(field);
    if (field.empty()) {
        return false;
    }
    const auto end = field.data() + field.size();
    const auto result = std::from_chars(field.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

// 每行一位客户，允许引号内包含逗号，两个连续引号表示一个引号。
// 带引号的姓名可以包含逗号，两个连续双引号表示字段里真正的引号，不能简单按逗号切开。
bool splitCsvLine(std::string_view line, std::vector<std::string>& fields) {
    fields.clear();
    while (true) {
        // 读到左引号后，先在引号里面找字段结尾。姓名中的逗号是内容，不能在这里分列。
        // 连续的两个引号表示姓名里确实有一个引号。直到真正闭合，才继续读取下一列。
        std::string field;
        if (!line.empty() && line.front() == '"') {
            line.remove_prefix(1);
            while (true) {
                const auto quote = line.find('"');
                if (quote == std::string_view::npos) {
                    return false;
                }
                field.append(line.substr(0, quote));
                line.remove_prefix(quote + 1);
                if (line.empty() || line.front() == ',') {
                    break;
                }
                if (line.front() != '"') {
                    return false;
                }
                field.push_back('"');
                line.remove_prefix(1);
            }
        } else {
            const auto token = line.substr(0, line.find(','));
            if (token.find('"') != std::string_view::npos) {
                return false;
            }
            field.assign(trim(token));
            line.remove_prefix(token.size());
        }
        fields.push_back(std::move(field));
        if (line.empty()) {
            return true;
        }
        line.remove_prefix(1);
    }
}

} // namespace

// 08:00 对应 0，19:59 对应 719。没有填写办理时长与填了 0 是两回事，0 分钟不合法。
bool validateCustomer(const Customer& customer, std::string& error) {
    if (trim(customer.name).empty()) {
        error = "姓名（name）不能为空";
    } else if (customer.arrivalMinute < 0 ||
               customer.arrivalMinute >= SimulationConfig::businessMinutes) {
        error = "到达时间（arrival_minute）须为 0 至 719 分钟";
    } else if (customer.serviceType != ServiceType::General &&
               customer.serviceType != ServiceType::Special) {
        error = "业务类型（service_type）须为 general 或 special";
    } else if (customer.fixedServiceMinutes.has_value() &&
               (*customer.fixedServiceMinutes < 1 ||
                *customer.fixedServiceMinutes >
                    (customer.serviceType == ServiceType::General ? 5 : 15))) {
        error = customer.serviceType == ServiceType::General
                    ? "一般业务办理时长（service_minutes）须为 1 至 5 分钟"
                    : "特殊业务办理时长（service_minutes）须为 1 至 15 分钟";
    } else {
        error.clear();
    }
    return error.empty();
}

// 读入时允许带或不带固定时长列。先核表头，再按列数和类型逐行检查。
bool importCustomersCsv(std::istream& input, std::vector<Customer>& customers, std::string& error) {
    std::string line;
    std::vector<std::string> fields;
    if (!std::getline(input, line)) {
        error = "无法读取 CSV 表头";
        return false;
    }
    if (line.compare(0, 3, "\xef\xbb\xbf") == 0) {
        line.erase(0, 3);
    }
    // 先看表头，才知道后面每行应该有几格。三列表示不指定时长，四列就必须真的填上合法时长。
    // 先把每一行放进临时名单，最后一行有错也不改变原来的名单。
    const std::vector<std::string> basicHeader{"name", "arrival_minute", "service_type"};
    auto fixedHeader = basicHeader;
    fixedHeader.push_back("service_minutes");
    if (!splitCsvLine(trim(line), fields) || (fields != basicHeader && fields != fixedHeader)) {
        error = "第 1 行：CSV 表头须为 name,arrival_minute,service_type，可加 service_minutes";
        return false;
    }
    const auto columnCount = fields.size();
    std::vector<Customer> imported;
    int lineNumber = 1;
    while (std::getline(input, line)) {
        ++lineNumber;
        const std::string prefix = "第 " + std::to_string(lineNumber) + " 行：";
        if (!splitCsvLine(trim(line), fields) || fields.size() != columnCount) {
            error = prefix + "CSV 格式错误或列数与表头不符";
            return false;
        }
        Customer customer;
        customer.name = trim(fields[0]);
        if (!parseInt(fields[1], customer.arrivalMinute)) {
            error = prefix + "到达时间（arrival_minute）须为整数";
            return false;
        }
        const auto type = trim(fields[2]);
        if (type == "special") {
            customer.serviceType = ServiceType::Special;
        } else if (type != "general") {
            error = prefix + "业务类型（service_type）须为 general 或 special";
            return false;
        }
        if (columnCount == fixedHeader.size()) {
            int minutes = 0;
            if (!parseInt(fields[3], minutes)) {
                error = prefix + "办理时长（service_minutes）须为整数";
                return false;
            }
            customer.fixedServiceMinutes = minutes;
        }
        // 这里的客户是局部变量，后面不会再用他的姓名，可以把字符串等资源交给容器接管。
        // move 只允许接收方使用移动操作。它本身不搬数据，也不保证源对象变空。
        if (!validateCustomer(customer, error)) {
            error = prefix + error;
            return false;
        }
        imported.push_back(std::move(customer));
    }
    if (input.bad() || !input.eof()) {
        error = "读取 CSV 时发生错误";
        return false;
    }
    // 整批通过才在这里替换原名单。前面任何一次返回 false，都不应该让原来的数据少一行。
    // 只有走到文件末尾且所有行都合法，才把这次的结果交给调用者。
    // 若把这一句提前放进逐行循环，错误行之前的半份名单就可能被当成完整输入。
    customers = std::move(imported);
    error.clear();
    return true;
}

// 随机生成也经过同一套客户校验，让程序生成的数据与手工输入遵守相同规则。
bool generateCustomers(int count, std::vector<Customer>& customers, std::string& error) {
    if (count < 1) {
        error = "生成客户数至少为 1";
        return false;
    }
    // 已经知道总人数，先为这批客户预留空间，然后每生成一个才追加一个。
    // 名单里的业务类型和到达时间在这里随机，未指定的办理时长要等真正叫号时再抽取。
    std::mt19937 random(std::random_device{}());
    std::uniform_int_distribution<int> arrival(0, SimulationConfig::businessMinutes - 1);
    std::bernoulli_distribution special;
    std::vector<Customer> generated;
    generated.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        Customer customer;
        customer.name = "示例客户 " + std::to_string(i + 1);
        customer.arrivalMinute = arrival(random);
        customer.serviceType = special(random) ? ServiceType::Special : ServiceType::General;
        if (!validateCustomer(customer, error)) {
            return false;
        }
        generated.push_back(std::move(customer));
    }
    customers = std::move(generated);
    return true;
}

} // namespace a3
