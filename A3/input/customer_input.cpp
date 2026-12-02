#include "customer_input.hpp"

#include "../model/window.hpp"

#include <charconv>
#include <cmath>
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

bool parseMinutes(std::string_view field, double& value) {
    field = trim(field);
    if (field.empty()) {
        return false;
    }
    const auto decimalPoint = field.find('.');
    if (decimalPoint != std::string_view::npos && field.size() - decimalPoint - 1 > 2) {
        return false;
    }
    const auto end = field.data() + field.size();
    const auto result = std::from_chars(field.data(), end, value, std::chars_format::fixed);
    return result.ec == std::errc{} && result.ptr == end && std::isfinite(value);
}

// 每行一位客户，允许引号内包含逗号，两个连续引号表示一个引号。
bool splitCsvLine(std::string_view line, std::vector<std::string>& fields) {
    fields.clear();
    while (true) {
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

bool validateCustomer(const Customer& customer, std::string& error) {
    if (trim(customer.name).empty()) {
        error = "姓名（name）不能为空";
    } else if (!std::isfinite(customer.arrivalMinute) || customer.arrivalMinute < 0 ||
               customer.arrivalMinute >= SimulationConfig::businessMinutes) {
        error = "到达时间（arrival_minute）须在 0 至 719.99 分钟之间";
    } else if (!isOnSimulationTick(customer.arrivalMinute)) {
        error = "到达时间（arrival_minute）最多保留两位小数";
    } else if (customer.serviceType != ServiceType::General &&
               customer.serviceType != ServiceType::Special) {
        error = "业务类型（service_type）须为 general 或 special";
    } else if (customer.fixedServiceMinutes.has_value() &&
               !isValidServiceDuration(customer.serviceType, *customer.fixedServiceMinutes)) {
        error = customer.serviceType == ServiceType::General
                    ? "一般业务办理时长（service_minutes）须为 1 至 5 分钟"
                    : "特殊业务办理时长（service_minutes）须为 1 至 15 分钟";
    } else if (customer.fixedServiceMinutes && !isOnSimulationTick(*customer.fixedServiceMinutes)) {
        error = "办理时长（service_minutes）最多保留两位小数";
    } else {
        error.clear();
    }
    return error.empty();
}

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
        if (!parseMinutes(fields[1], customer.arrivalMinute)) {
            error = prefix + "到达时间（arrival_minute）须为数字，最多两位小数";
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
            double minutes = 0;
            if (!parseMinutes(fields[3], minutes)) {
                error = prefix + "办理时长（service_minutes）须为数字，最多两位小数";
                return false;
            }
            customer.fixedServiceMinutes = minutes;
        }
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
    customers = std::move(imported);
    error.clear();
    return true;
}

bool generateCustomers(int count, std::vector<Customer>& customers, std::string& error) {
    if (count < 1) {
        error = "生成客户数至少为 1";
        return false;
    }
    std::mt19937 random(std::random_device{}());
    std::uniform_int_distribution<int> arrival(
        0, SimulationConfig::businessMinutes * SimulationConfig::timeTicksPerMinute - 1);
    std::bernoulli_distribution special;
    std::vector<Customer> generated;
    generated.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        Customer customer;
        customer.name = "示例客户 " + std::to_string(i + 1);
        customer.arrivalMinute =
            static_cast<double>(arrival(random)) / SimulationConfig::timeTicksPerMinute;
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
