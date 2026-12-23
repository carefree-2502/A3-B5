// 先走注册与登录，再检查改密、错误输入和重新打开数据库后的账号状态。

// 成员 1 系统账号存储自测：验证 PBKDF2-HMAC-SHA256 注册、登录、资料修改、改密与重启持久化。

#include "../account/account_store.hpp"
#include "../records/customer_records.hpp"
#include "../records/database.hpp"

#include <QByteArray>
#include <QCoreApplication>
#include <QSqlQuery>
#include <QString>
#include <QTemporaryDir>

#include <cstdlib>
#include <iostream>

namespace {

int g_failures = 0;

void check(bool passed, const char* expression, int line) {
    if (!passed) {
        ++g_failures;
        std::cerr << "FAIL line " << line << ": " << expression << '\n';
    }
}

#define CHECK(expression) check((expression), #expression, __LINE__)

void testUnopenedDatabaseRejected() {
    QSqlDatabase unopened;
    a3::AccountStore store(unopened);
    QString error;
    CHECK(!store.initialize(error));
    CHECK(!error.isEmpty());
}

void testAccountLifecycleAndPersistence(const QTemporaryDir& tempDir) {
    const QString dbPath = tempDir.filePath(QStringLiteral("accounts.db"));
    QByteArray initialSalt;
    QByteArray initialDigest;

    {
        QString error;
        QSqlDatabase db = a3::openAppDatabase(error, dbPath, QStringLiteral("conn_acct_1"));
        CHECK(db.isOpen());
        CHECK(error.isEmpty());

        a3::AccountStore store(db);
        CHECK(store.initialize(error));
        CHECK(error.isEmpty());

        // 注册输入校验：空用户名、空密码、确认密码不一致均应拦截。
        CHECK(!store.registerAccount(QStringLiteral("   "), QStringLiteral("pass123"),
                                     QStringLiteral("pass123"), error));
        CHECK(!store.registerAccount(QStringLiteral("alice"), QString(), QString(), error));
        CHECK(!store.registerAccount(QStringLiteral("alice"), QStringLiteral("pass123"),
                                     QStringLiteral("pass456"), error));

        // 正常注册（首尾空白归一化）与重复用户名拦截。
        CHECK(store.registerAccount(QStringLiteral("  alice  "), QStringLiteral("pass123"),
                                    QStringLiteral("pass123"), error));
        CHECK(!store.registerAccount(QStringLiteral("alice"), QStringLiteral("other999"),
                                     QStringLiteral("other999"), error));

        // 校验落库凭据遵循 PBKDF2-HMAC-SHA256、600,000 次迭代与独立随机盐。
        QSqlQuery query(db);
        CHECK(query.exec(QStringLiteral(
            "SELECT display_name, algorithm, iterations, salt, password_digest "
            "FROM accounts WHERE username = 'alice'")));
        CHECK(query.next());
        CHECK(query.value(0).toString() == QStringLiteral("alice"));
        CHECK(query.value(1).toString() == QStringLiteral("pbkdf2-hmac-sha256"));
        CHECK(query.value(2).toInt() == 600000);
        initialSalt = query.value(3).toByteArray();
        initialDigest = query.value(4).toByteArray();
        CHECK(initialSalt.size() == 16);
        CHECK(initialDigest.size() == 32);

        // 登录校验：不存在用户与错误密码失败，正确密码成功。
        a3::AccountProfile profile;
        CHECK(!store.login(QStringLiteral("ghost"), QStringLiteral("pass123"), profile, error));
        CHECK(!store.login(QStringLiteral("alice"), QStringLiteral("wrong"), profile, error));
        CHECK(store.login(QStringLiteral(" alice "), QStringLiteral("pass123"), profile, error));
        CHECK(profile.username == QStringLiteral("alice"));
        CHECK(profile.displayName == QStringLiteral("alice"));

        // 修改显示名称：空白应拦截，合法名称应更新 profile 与数据库。
        CHECK(!store.updateDisplayName(profile, QStringLiteral("   "), error));
        CHECK(store.updateDisplayName(profile, QStringLiteral("  爱丽丝  "), error));
        CHECK(profile.displayName == QStringLiteral("爱丽丝"));

        // 改密：原密码错误或新密码不一致失败；正确改密后应生成新盐并拒绝旧密码。
        CHECK(!store.changePassword(QStringLiteral("alice"), QStringLiteral("wrong"),
                                    QStringLiteral("newpass"), QStringLiteral("newpass"), error));
        CHECK(!store.changePassword(QStringLiteral("alice"), QStringLiteral("pass123"),
                                    QStringLiteral("newpass"), QStringLiteral("mismatch"), error));
        CHECK(store.changePassword(QStringLiteral("alice"), QStringLiteral("pass123"),
                                   QStringLiteral("newpass"), QStringLiteral("newpass"), error));

        QSqlQuery updatedQuery(db);
        CHECK(updatedQuery.exec(QStringLiteral(
            "SELECT salt, password_digest FROM accounts WHERE username = 'alice'")));
        CHECK(updatedQuery.next());
        CHECK(updatedQuery.value(0).toByteArray() != initialSalt);
        CHECK(updatedQuery.value(1).toByteArray() != initialDigest);

        // 同库写入办理记录，验证账号表与业务记录表互不影响。
        a3::ServiceRecord record;
        record.businessDate = "2026-12-17";
        record.ticketNumber = 1;
        record.name = "陈晓";
        record.serviceType = a3::ServiceType::General;
        record.arrivalMinute = 0;
        record.startMinute = 0;
        record.endMinute = 5;
        record.serviceMinutes = 5;
        CHECK(a3::replaceRecordsForDate(db, "2026-12-17", {record}, error));
    }

    // 模拟应用重启：用新连接重新打开同一数据库，验证新密码、资料与记录均保留。
    QString reopenError;
    QSqlDatabase reopened =
        a3::openAppDatabase(reopenError, dbPath, QStringLiteral("conn_acct_2"));
    CHECK(reopened.isOpen());
    a3::AccountStore reopenedStore(reopened);
    CHECK(reopenedStore.initialize(reopenError));

    a3::AccountProfile profile;
    CHECK(!reopenedStore.login(QStringLiteral("alice"), QStringLiteral("pass123"), profile,
                               reopenError));
    CHECK(reopenedStore.login(QStringLiteral("alice"), QStringLiteral("newpass"), profile,
                              reopenError));
    CHECK(profile.username == QStringLiteral("alice"));
    CHECK(profile.displayName == QStringLiteral("爱丽丝"));

    const auto count = a3::countRecordsByDate(reopened, "2026-12-17", reopenError);
    CHECK(count.has_value() && *count == 1);
}

} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    testUnopenedDatabaseRejected();

    QTemporaryDir tempDir;
    CHECK(tempDir.isValid());
    if (tempDir.isValid()) {
        testAccountLifecycleAndPersistence(tempDir);
    }

    if (g_failures == 0) {
        std::cout << "A3 成员 1 账号存储自测全部通过。\n";
        return EXIT_SUCCESS;
    }
    std::cout << g_failures << " CHECK(S) FAILED\n";
    return EXIT_FAILURE;
}
