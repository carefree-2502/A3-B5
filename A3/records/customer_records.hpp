// 同日更换整批记录时，旧的五条可能变成三条。只逐条更新会多留下两位客户。
// 实现细节见同目录 customer_records.cpp。

#pragma once

#include "../model/record.hpp"

#include <QSqlDatabase>
#include <QString>

#include <optional>
#include <string>
#include <vector>

namespace a3 {

// 校验整批待保存的模拟记录：营业日须一致、编号不能重复、每条须已办结且合法。
// 允许 records 为空（用于空结果覆盖已有日期的场景）。
bool validateRecordBatch(const std::vector<ServiceRecord>& records, const std::string& businessDate,
                         QString& errorMessage);

// 查询指定营业日已保存的记录条数；查询失败返回 std::nullopt 并写入 errorMessage。
std::optional<int> countRecordsByDate(const QSqlDatabase& database, const std::string& businessDate,
                                      QString& errorMessage);

// 在单个事务内覆盖保存指定营业日的全部记录：先删旧记录再插入新记录，任一步失败则回滚。
bool replaceRecordsForDate(QSqlDatabase& database, const std::string& businessDate,
                           const std::vector<ServiceRecord>& records, QString& errorMessage);

// 按营业日和取号编号查询单条记录。
// 找不到时返回 std::nullopt 且 errorMessage 为空；数据库报错时 errorMessage 非空。
std::optional<ServiceRecord> findRecord(const QSqlDatabase& database,
                                        const std::string& businessDate, int ticketNumber,
                                        QString& errorMessage);

// 查询指定营业日的全部记录（按取号编号升序）；失败时写入 errorMessage。
std::vector<ServiceRecord> listRecordsByDate(const QSqlDatabase& database,
                                             const std::string& businessDate,
                                             QString& errorMessage);

// 查询数据库中已保存的所有营业日（按日期降序）；失败时写入 errorMessage。
std::vector<std::string> listBusinessDates(const QSqlDatabase& database, QString& errorMessage);

// 按营业日和原取号编号更正一条记录；保存前检查时间与业务时长范围。
bool updateRecord(QSqlDatabase& database, const std::string& businessDate, int originalTicketNumber,
                  const ServiceRecord& updated, QString& errorMessage);

} // namespace a3
