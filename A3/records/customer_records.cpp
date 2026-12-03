#include "customer_records.hpp"

#include "../statistics/daily_statistics.hpp"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <unordered_set>

namespace a3 {
namespace {

QString toQString(const std::string& text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

std::string toStdString(const QString& text) {
    return text.toUtf8().toStdString();
}

QString serviceTypeToString(ServiceType type) {
    return (type == ServiceType::Special) ? QStringLiteral("special") : QStringLiteral("general");
}

bool parseServiceType(const QString& text, ServiceType& type) {
    if (text == QStringLiteral("general")) {
        type = ServiceType::General;
        return true;
    }
    if (text == QStringLiteral("special")) {
        type = ServiceType::Special;
        return true;
    }
    return false;
}

bool ensureDatabaseOpen(const QSqlDatabase& database, QString& errorMessage) {
    errorMessage.clear();
    if (!database.isOpen()) {
        errorMessage = QStringLiteral("数据库尚未打开");
        return false;
    }
    return true;
}

bool failWithRollback(QSqlDatabase& database, const QString& reason, QString& errorMessage) {
    database.rollback();
    errorMessage = reason;
    return false;
}

// 从已经定位到某一行结果的 QSqlQuery 中读取 8 个字段（避免 find 和 list 写两遍映射）。
bool readRecordRow(const QSqlQuery& query, ServiceRecord& record, QString& errorMessage) {
    ServiceType type = ServiceType::General;
    if (!parseServiceType(query.value(3).toString(), type)) {
        errorMessage = QStringLiteral("数据库中的业务类型字段无效");
        return false;
    }
    record.businessDate = toStdString(query.value(0).toString());
    record.ticketNumber = query.value(1).toInt();
    record.name = toStdString(query.value(2).toString());
    record.serviceType = type;
    record.arrivalMinute = query.value(4).toInt();
    record.startMinute = query.value(5).toInt();
    record.endMinute = query.value(6).toInt();
    record.serviceMinutes = query.value(7).toInt();
    return true;
}

} // namespace

bool validateRecordBatch(const std::vector<ServiceRecord>& records, const std::string& businessDate,
                         QString& errorMessage) {
    errorMessage.clear();
    if (businessDate.empty()) {
        errorMessage = QStringLiteral("营业日不能为空");
        return false;
    }

    std::unordered_set<int> seenTickets;
    for (const ServiceRecord& record : records) {
        if (record.businessDate != businessDate) {
            errorMessage = QStringLiteral("记录中的营业日与当前保存的营业日不一致");
            return false;
        }
        std::string reason;
        if (!validateCompletedRecord(record, reason)) {
            errorMessage = toQString(reason);
            return false;
        }
        // insert().second 为 false 表示集合里已经存在同一个取号编号
        if (!seenTickets.insert(record.ticketNumber).second) {
            errorMessage = QStringLiteral("存在重复的取号编号：%1").arg(record.ticketNumber);
            return false;
        }
    }
    return true;
}

std::optional<int> countRecordsByDate(const QSqlDatabase& database, const std::string& businessDate,
                                      QString& errorMessage) {
    if (!ensureDatabaseOpen(database, errorMessage)) {
        return std::nullopt;
    }
    if (businessDate.empty()) {
        errorMessage = QStringLiteral("营业日不能为空");
        return std::nullopt;
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM service_records WHERE business_date = ?"));
    query.addBindValue(toQString(businessDate));
    if (!query.exec() || !query.next()) {
        errorMessage = query.lastError().text();
        return std::nullopt;
    }
    return query.value(0).toInt();
}

bool replaceRecordsForDate(QSqlDatabase& database, const std::string& businessDate,
                           const std::vector<ServiceRecord>& records, QString& errorMessage) {
    if (!validateRecordBatch(records, businessDate, errorMessage)) {
        return false;
    }
    if (!ensureDatabaseOpen(database, errorMessage)) {
        return false;
    }
    if (!database.transaction()) {
        errorMessage = database.lastError().text();
        return false;
    }

    QSqlQuery deleteQuery(database);
    deleteQuery.prepare(QStringLiteral("DELETE FROM service_records WHERE business_date = ?"));
    deleteQuery.addBindValue(toQString(businessDate));
    if (!deleteQuery.exec()) {
        return failWithRollback(database, deleteQuery.lastError().text(), errorMessage);
    }

    QSqlQuery insertQuery(database);
    insertQuery.prepare(QStringLiteral("INSERT INTO service_records ("
                                       "business_date, ticket_number, name, service_type, "
                                       "arrival_minute, start_minute, end_minute, service_minutes"
                                       ") VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));

    for (const ServiceRecord& record : records) {
        // 循环复用同一条预编译 SQL 时要用 bindValue(序号, 值) 按下标覆盖，避免 addBindValue 越绑越多
        insertQuery.bindValue(0, toQString(record.businessDate));
        insertQuery.bindValue(1, record.ticketNumber);
        insertQuery.bindValue(2, toQString(record.name));
        insertQuery.bindValue(3, serviceTypeToString(record.serviceType));
        insertQuery.bindValue(4, record.arrivalMinute);
        insertQuery.bindValue(5, *record.startMinute);
        insertQuery.bindValue(6, *record.endMinute);
        insertQuery.bindValue(7, *record.serviceMinutes);
        if (!insertQuery.exec()) {
            return failWithRollback(database, insertQuery.lastError().text(), errorMessage);
        }
    }

    if (!database.commit()) {
        return failWithRollback(database, database.lastError().text(), errorMessage);
    }
    return true;
}

std::optional<ServiceRecord> findRecord(const QSqlDatabase& database,
                                        const std::string& businessDate, int ticketNumber,
                                        QString& errorMessage) {
    if (!ensureDatabaseOpen(database, errorMessage)) {
        return std::nullopt;
    }

    QSqlQuery query(database);
    query.prepare(
        QStringLiteral("SELECT business_date, ticket_number, name, service_type, "
                       "arrival_minute, start_minute, end_minute, service_minutes "
                       "FROM service_records WHERE business_date = ? AND ticket_number = ?"));
    query.addBindValue(toQString(businessDate));
    query.addBindValue(ticketNumber);
    if (!query.exec()) {
        errorMessage = query.lastError().text();
        return std::nullopt;
    }
    if (!query.next()) {
        return std::nullopt; // 查无此号：errorMessage 保持为空
    }

    ServiceRecord record;
    if (!readRecordRow(query, record, errorMessage)) {
        return std::nullopt;
    }
    return record;
}

std::vector<ServiceRecord> listRecordsByDate(const QSqlDatabase& database,
                                             const std::string& businessDate,
                                             QString& errorMessage) {
    std::vector<ServiceRecord> results;
    if (!ensureDatabaseOpen(database, errorMessage)) {
        return results;
    }

    QSqlQuery query(database);
    query.prepare(
        QStringLiteral("SELECT business_date, ticket_number, name, service_type, "
                       "arrival_minute, start_minute, end_minute, service_minutes "
                       "FROM service_records WHERE business_date = ? ORDER BY ticket_number ASC"));
    query.addBindValue(toQString(businessDate));
    if (!query.exec()) {
        errorMessage = query.lastError().text();
        return results;
    }

    while (query.next()) {
        ServiceRecord record;
        if (!readRecordRow(query, record, errorMessage)) {
            results.clear();
            return results;
        }
        results.push_back(record);
    }
    return results;
}

std::vector<std::string> listBusinessDates(const QSqlDatabase& database, QString& errorMessage) {
    std::vector<std::string> dates;
    if (!ensureDatabaseOpen(database, errorMessage)) {
        return dates;
    }

    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT DISTINCT business_date FROM service_records ORDER BY business_date DESC"))) {
        errorMessage = query.lastError().text();
        return dates;
    }

    while (query.next()) {
        dates.push_back(toStdString(query.value(0).toString()));
    }
    return dates;
}

bool updateRecord(QSqlDatabase& database, const std::string& businessDate, int originalTicketNumber,
                  const ServiceRecord& updated, QString& errorMessage) {
    if (!ensureDatabaseOpen(database, errorMessage)) {
        return false;
    }
    if (businessDate.empty() || originalTicketNumber <= 0) {
        errorMessage = QStringLiteral("营业日和原取号编号无效");
        return false;
    }
    if (updated.businessDate != businessDate || updated.ticketNumber != originalTicketNumber) {
        errorMessage = QStringLiteral("更正记录时不能修改营业日或取号编号");
        return false;
    }

    std::string reason;
    if (!validateCompletedRecord(updated, reason)) {
        errorMessage = toQString(reason);
        return false;
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("UPDATE service_records "
                                 "SET name = ?, service_type = ?, arrival_minute = ?, "
                                 "start_minute = ?, end_minute = ?, service_minutes = ? "
                                 "WHERE business_date = ? AND ticket_number = ?"));
    query.addBindValue(toQString(updated.name));
    query.addBindValue(serviceTypeToString(updated.serviceType));
    query.addBindValue(updated.arrivalMinute);
    query.addBindValue(*updated.startMinute);
    query.addBindValue(*updated.endMinute);
    query.addBindValue(*updated.serviceMinutes);
    query.addBindValue(toQString(businessDate));
    query.addBindValue(originalTicketNumber);

    if (!query.exec()) {
        errorMessage = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() == 0) {
        errorMessage = QStringLiteral("未找到需要更正的记录");
        return false;
    }
    return true;
}

} // namespace a3
