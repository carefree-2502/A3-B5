// 先找到本机可写目录，打开 SQLite 连接并准备记录表。账号模块拿同一条连接建立自己的表。

#include "database.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

namespace a3 {

QString defaultDatabasePath() {
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dataDir.isEmpty()) {
        dataDir = QDir::currentPath();
    }
    return QDir(dataDir).filePath(QStringLiteral("a3_bank.db"));
}

bool initializeRecordSchema(const QSqlDatabase& database, QString& errorMessage) {
    errorMessage.clear();
    if (!database.isOpen()) {
        errorMessage = QStringLiteral("数据库尚未打开");
        return false;
    }

    QSqlQuery query(database);
    // 为 business_date 和 ticket_number 建立联合唯一约束，每个营业日同一编号只能有一条记录。
    // 表里的 id 是自增主键。用户查人的时候用营业日和号码，两者组合起来另有唯一约束。
    // 同一个号码明天可以再发，同一天也能有两个同名客户，不能只凭名字或号码认人。
    const QString ddl = QStringLiteral("CREATE TABLE IF NOT EXISTS service_records ("
                                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                                       "business_date TEXT NOT NULL,"
                                       "ticket_number INTEGER NOT NULL,"
                                       "name TEXT NOT NULL,"
                                       "service_type TEXT NOT NULL,"
                                       "arrival_minute INTEGER NOT NULL,"
                                       "start_minute INTEGER NOT NULL,"
                                       "end_minute INTEGER NOT NULL,"
                                       "service_minutes INTEGER NOT NULL,"
                                       "UNIQUE(business_date, ticket_number)"
                                       ")");

    if (!query.exec(ddl)) {
        errorMessage = query.lastError().text();
        return false;
    }
    return true;
}

QSqlDatabase openAppDatabase(QString& errorMessage, const QString& dbPath,
                             const QString& connectionName) {
    errorMessage.clear();
    const QString targetPath = dbPath.isEmpty() ? defaultDatabasePath() : dbPath;

    // 测试时可能使用 ":memory:" 内存数据库，不需要创建磁盘目录。
    if (targetPath != QStringLiteral(":memory:")) {
        const QDir parentDir = QFileInfo(targetPath).dir();
        if (!parentDir.exists() && !parentDir.mkpath(QStringLiteral("."))) {
            errorMessage = QStringLiteral("无法创建数据库目录：%1").arg(parentDir.absolutePath());
            return {};
        }
    }

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        errorMessage = QStringLiteral("未找到 SQLite 数据库驱动 (QSQLITE)");
        return {};
    }

    QSqlDatabase db = QSqlDatabase::contains(connectionName)
                          ? QSqlDatabase::database(connectionName, false)
                          : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);

    if (db.isOpen() && db.databaseName() != targetPath) {
        db.close();
    }
    db.setDatabaseName(targetPath);

    if (!db.isOpen() && !db.open()) {
        errorMessage = db.lastError().text();
        return {};
    }
    if (!initializeRecordSchema(db, errorMessage)) {
        db.close();
        return {};
    }
    return db;
}

} // namespace a3
