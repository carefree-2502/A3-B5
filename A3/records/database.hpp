// 跨天允许再次出现 001，因此仅凭取号编号无法唯一确定一条记录。
// 实现细节见同目录 database.cpp。

#pragma once

#include <QSqlDatabase>
#include <QString>

namespace a3 {

// 返回默认数据库文件路径（位于系统 AppLocalDataLocation 下的 a3_bank.db）。
QString defaultDatabasePath();

// 在指定连接上初始化办理记录表 service_records（含营业日+编号联合唯一约束）。
bool initializeRecordSchema(const QSqlDatabase& database, QString& errorMessage);

// 打开或创建 SQLite 数据库并建表；dbPath 为空时使用默认路径。
// 返回的连接可直接传递给成员 1 的 AccountFlow / AccountStore 复用。
QSqlDatabase openAppDatabase(QString& errorMessage, const QString& dbPath = QString(),
                             const QString& connectionName = QStringLiteral("a3_bank"));

} // namespace a3
