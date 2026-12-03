#pragma once

#include <QSqlDatabase>
#include <QString>

namespace a3 {

struct AccountProfile {
    QString username;
    QString displayName;
};

class AccountStore {
public:
    explicit AccountStore(const QSqlDatabase& database);

    // 使用调用方已经打开的 SQLite 连接，只初始化账号表。
    bool initialize(QString& error);
    bool registerAccount(const QString& username, const QString& password,
                         const QString& confirmation, QString& error);
    bool login(const QString& username, const QString& password,
               AccountProfile& profile, QString& error) const;
    bool updateDisplayName(AccountProfile& profile, const QString& displayName, QString& error);
    bool changePassword(const QString& username, const QString& currentPassword,
                        const QString& newPassword, const QString& confirmation, QString& error);

private:
    QSqlDatabase database_;
};

} // namespace a3
