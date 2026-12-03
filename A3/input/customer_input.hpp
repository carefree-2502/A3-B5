#pragma once

#include "../model/customer.hpp"

#include <iosfwd>
#include <vector>

namespace a3 {

// 成功时清空 error，失败时返回可直接显示的原因。
bool validateCustomer(const Customer& customer, std::string& error);

// 只在全部读取成功时替换 customers，保留文件中的客户顺序。
bool importCustomersCsv(std::istream& input, std::vector<Customer>& customers, std::string& error);

// 生成尚未取号、未指定办理时长的客户。
bool generateCustomers(int count, std::vector<Customer>& customers, std::string& error);

} // namespace a3
