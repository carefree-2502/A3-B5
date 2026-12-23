// 账号表保存用户名、显示名和密码校验所需的数据。注册时生成盐，登录时取回原来的盐重新计算。

#include "account_store.hpp"

#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QSqlQuery>
#include <QVariant>

namespace a3 {
namespace {

constexpr int iterations = 600000;
constexpr int digestSize = 32;
constexpr int saltSize = 16;

const auto algorithm = QStringLiteral("pbkdf2-hmac-sha256");
const auto invalidLogin = QStringLiteral("用户名或密码错误");
const auto storageError = QStringLiteral("账号数据库操作失败");

// 盐随账号记录保存，登录时要能再次取出。即便两个人密码相同，也各自使用独立的盐。
QByteArray newSalt() {
    quint32 words[saltSize / sizeof(quint32)];
    QRandomGenerator::system()->fillRange(words);
    return QByteArray(reinterpret_cast<const char*>(words), saltSize);
}

QByteArray derivePassword(const QString& password, const QByteArray& salt) {
    return QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256, password.toUtf8(), salt, iterations, digestSize);
}

bool matchesDigest(const QByteArray& actual, const QByteArray& expected) {
    if (actual.size() != digestSize || expected.size() != digestSize) {
        return false;
    }
    unsigned int difference = 0;
    for (int i = 0; i < digestSize; ++i) {
        difference |= static_cast<unsigned char>(actual[i]) ^
                      static_cast<unsigned char>(expected[i]);
    }
    return difference == 0;
}

bool validateNewPassword(const QString& password, const QString& confirmation, QString& error) {
    if (password.isEmpty()) {
        error = QStringLiteral("密码不能为空");
    } else if (password != confirmation) {
        error = QStringLiteral("两次输入的密码不一致");
    } else {
        error.clear();
    }
    return error.isEmpty();
}

struct VerifiedAccount {
    AccountProfile profile;
    QByteArray salt;
    QByteArray digest;
};

// 先按用户名找到原记录。查不到和密码错误都返回同一登录提示。
bool verifyAccount(const QSqlDatabase& database, const QString& username, const QString& password,
                   VerifiedAccount& account, QString& error) {
    if (!database.isOpen()) {
        error = storageError;
        return false;
    }
    if (username.isEmpty() || password.isEmpty()) {
        error = invalidLogin;
        return false;
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT display_name, algorithm, iterations, salt, password_digest "
        "FROM accounts WHERE username = ?"));
    query.addBindValue(username);
    if (!query.exec()) {
        error = storageError;
        return false;
    }
    if (!query.next()) {
        error = invalidLogin;
        return false;
    }
    const auto displayName = query.value(0).toString();
    // 注册时把盐和派生结果一起存入。校验时要复用原参数，否则同一个密码也会算出不同的值。
    // 数据库取出的算法、迭代次数和长度都要与程序预期匹配。通过后才拿输入密码和原盐重新计算。
    // 比较派生值就能验证密码，登录过程不需要从数据库还原原密码。
    const auto salt = query.value(3).toByteArray();
    const auto digest = query.value(4).toByteArray();
    if (query.value(1).toString() != algorithm || query.value(2).toInt() != iterations ||
        salt.size() != saltSize || digest.size() != digestSize) {
        error = QStringLiteral("账号凭据格式无效");
        return false;
    }
    query.finish();
    // 只比较这次算出的结果与原记录，无须也不能从保存的派生值还原明文。
    if (!matchesDigest(derivePassword(password, salt), digest)) {
        error = invalidLogin;
        return false;
    }
    account = {{username, displayName}, salt, digest};
    error.clear();
    return true;
}

} // namespace

AccountStore::AccountStore(const QSqlDatabase& database) : database_(database) {}

bool AccountStore::initialize(QString& error) {
    if (!database_.isOpen() || database_.driverName() != QStringLiteral("QSQLITE")) {
        error = QStringLiteral("请先打开 SQLite 数据库");
        return false;
    }
    QSqlQuery query(database_);
    if (!query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS accounts ("
            "username TEXT NOT NULL PRIMARY KEY,"
            "display_name TEXT NOT NULL,"
            "algorithm TEXT NOT NULL,"
            "iterations INTEGER NOT NULL,"
            "salt BLOB NOT NULL,"
            "password_digest BLOB NOT NULL)"))) {
        error = storageError;
        return false;
    }
    error.clear();
    return true;
}

// 注册时确认两次密码一致，再由数据库的唯一性约束兜住重复用户名。
bool AccountStore::registerAccount(const QString& username, const QString& password,
                                   const QString& confirmation, QString& error) {
    if (!database_.isOpen()) {
        error = storageError;
        return false;
    }
    const auto key = username.trimmed();
    if (key.isEmpty()) {
        error = QStringLiteral("用户名不能为空");
        return false;
    }
    if (!validateNewPassword(password, confirmation, error)) {
        return false;
    }
    // 注册时给这次密码生成独立的盐。两人即使用相同的密码，保存的结果也通常不同。
    // 登录要取回这一份盐重新计算，不能再生成一份新盐。
    const auto salt = newSalt();
    const auto digest = derivePassword(password, salt);
    if (digest.size() != digestSize) {
        error = QStringLiteral("无法生成密码派生值");
        return false;
    }
    QSqlQuery query(database_);
    query.prepare(QStringLiteral(
        "INSERT INTO accounts (username, display_name, algorithm, iterations, salt, "
        "password_digest) VALUES (?, ?, ?, ?, ?, ?) ON CONFLICT(username) DO NOTHING"));
    query.addBindValue(key);
    query.addBindValue(key);
    query.addBindValue(algorithm);
    query.addBindValue(iterations);
    query.addBindValue(salt);
    query.addBindValue(digest);
    if (!query.exec()) {
        error = storageError;
        return false;
    }
    if (query.numRowsAffected() != 1) {
        error = QStringLiteral("用户名已存在");
        return false;
    }
    return true;
}

bool AccountStore::login(const QString& username, const QString& password,
                         AccountProfile& profile, QString& error) const {
    VerifiedAccount account;
    if (!verifyAccount(database_, username.trimmed(), password, account, error)) {
        return false;
    }
    profile = account.profile;
    return true;
}

bool AccountStore::updateDisplayName(AccountProfile& profile, const QString& displayName,
                                     QString& error) {
    if (!database_.isOpen()) {
        error = storageError;
        return false;
    }
    const auto name = displayName.trimmed();
    if (name.isEmpty()) {
        error = QStringLiteral("显示名称不能为空");
        return false;
    }
    QSqlQuery query(database_);
    query.prepare(QStringLiteral("UPDATE accounts SET display_name = ? WHERE username = ?"));
    query.addBindValue(name);
    query.addBindValue(profile.username);
    if (!query.exec() || query.numRowsAffected() != 1) {
        error = storageError;
        return false;
    }
    profile.displayName = name;
    error.clear();
    return true;
}

// 先验证旧密码，再生成新盐和新派生值。更新条件还要匹配原记录，防止覆盖另一处刚做的修改。
bool AccountStore::changePassword(const QString& username, const QString& currentPassword,
                                  const QString& newPassword, const QString& confirmation,
                                  QString& error) {
    if (!validateNewPassword(newPassword, confirmation, error)) {
        return false;
    }
    VerifiedAccount account;
    if (!verifyAccount(database_, username.trimmed(), currentPassword, account, error)) {
        if (error == invalidLogin) {
            error = QStringLiteral("原密码错误");
        }
        return false;
    }
    const auto salt = newSalt();
    const auto digest = derivePassword(newPassword, salt);
    if (digest.size() != digestSize) {
        error = QStringLiteral("无法生成密码派生值");
        return false;
    }
    // 改密前已经核实旧密码。写回时再检查旧凭据是否仍然匹配，防止把刚发生的另一笔改密覆盖掉。
    QSqlQuery query(database_);
    // 仅更新刚验证过的凭据，避免覆盖其他连接已修改的密码。
    query.prepare(QStringLiteral(
        "UPDATE accounts SET salt = ?, password_digest = ? "
        "WHERE username = ? AND salt = ? AND password_digest = ?"));
    query.addBindValue(salt);
    query.addBindValue(digest);
    query.addBindValue(account.profile.username);
    query.addBindValue(account.salt);
    query.addBindValue(account.digest);
    if (!query.exec() || query.numRowsAffected() != 1) {
        error = QStringLiteral("密码未更新，请重试");
        return false;
    }
    error.clear();
    return true;
}

} // namespace a3
