// 看 testTransactionRollbackOnInsertFailure。让写入进行到一半才失败，随后读回旧数据核对回滚。

// 成员 4 数据库模块自测：验证 SQLite 建表、事务覆盖/回滚、查询与更正。

#include "../records/customer_records.hpp"
#include "../records/database.hpp"
#include "../statistics/daily_statistics.hpp"

#include <QCoreApplication>
#include <QSqlQuery>
#include <QTemporaryDir>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool passed, const char* expression, int line) {
    if (!passed) {
        ++g_failures;
        std::cerr << "FAIL line " << line << ": " << expression << '\n';
    }
}

#define CHECK(expression) check((expression), #expression, __LINE__)

bool nearlyEqual(double a, double b) {
    return std::fabs(a - b) < 1e-9;
}

a3::ServiceRecord makeRecord(const std::string& date, int ticket, const std::string& name,
                             a3::ServiceType type, int arrival, int start, int end) {
    a3::ServiceRecord rec;
    rec.businessDate = date;
    rec.ticketNumber = ticket;
    rec.name = name;
    rec.serviceType = type;
    rec.arrivalMinute = arrival;
    rec.startMinute = start;
    rec.endMinute = end;
    rec.serviceMinutes = end - start;
    return rec;
}

void testSaveQueryAndPersistence(const QTemporaryDir& tempDir) {
    const QString dbPath = tempDir.filePath(QStringLiteral("persistence.db"));
    QString err;
    {
        QSqlDatabase db = a3::openAppDatabase(err, dbPath, QStringLiteral("conn_save_1"));
        CHECK(db.isOpen());
        CHECK(err.isEmpty());

        const std::vector<a3::ServiceRecord> day1 = {
            makeRecord("2026-12-01", 1, "anon", a3::ServiceType::General, 0, 0, 5),
            makeRecord("2026-12-01", 2, "tomori", a3::ServiceType::Special, 1, 1, 16),
            makeRecord("2026-12-01", 3, "soyo", a3::ServiceType::General, 1, 1, 3),
            makeRecord("2026-12-01", 4, "taki", a3::ServiceType::General, 6, 6, 10),
            makeRecord("2026-12-01", 5, "rana", a3::ServiceType::Special, 10, 16, 24),
        };
        CHECK(a3::replaceRecordsForDate(db, "2026-12-01", day1, err));
        CHECK(a3::replaceRecordsForDate(
            db, "2026-12-02",
            {makeRecord("2026-12-02", 1, "anon", a3::ServiceType::General, 0, 0, 2)}, err));
    }

    // 模拟重启后用新连接重新打开同一个数据库文件
    QSqlDatabase reopened = a3::openAppDatabase(err, dbPath, QStringLiteral("conn_save_2"));
    CHECK(reopened.isOpen());

    const auto count1 = a3::countRecordsByDate(reopened, "2026-12-01", err);
    CHECK(count1.has_value() && *count1 == 5);

    const auto found = a3::findRecord(reopened, "2026-12-01", 3, err);
    CHECK(found.has_value() && found->name == "soyo" && *found->serviceMinutes == 2);

    const auto missing = a3::findRecord(reopened, "2026-12-01", 99, err);
    CHECK(!missing.has_value() && err.isEmpty());

    const auto loaded = a3::listRecordsByDate(reopened, "2026-12-01", err);
    CHECK(loaded.size() == 5);

    const a3::DailyStatistics stats = a3::computeDailyStatistics(loaded, "2026-12-01");
    CHECK(stats.general.count == 3);
    CHECK(nearlyEqual(*stats.general.averageStayMinutes, 11.0 / 3.0));
    CHECK(stats.special.count == 2);
    CHECK(nearlyEqual(*stats.special.averageStayMinutes, 14.5));

    const auto dates = a3::listBusinessDates(reopened, err);
    CHECK(dates.size() == 2 && dates[0] == "2026-12-02" && dates[1] == "2026-12-01");
}

void testOverwriteAndEmptyOverwrite(const QTemporaryDir& tempDir) {
    const QString dbPath = tempDir.filePath(QStringLiteral("overwrite.db"));
    QString err;
    QSqlDatabase db = a3::openAppDatabase(err, dbPath, QStringLiteral("conn_overwrite"));
    CHECK(db.isOpen());

    CHECK(a3::replaceRecordsForDate(
        db, "2026-12-01", {makeRecord("2026-12-01", 1, "甲", a3::ServiceType::General, 0, 0, 3)},
        err));
    CHECK(a3::replaceRecordsForDate(
        db, "2026-12-02", {makeRecord("2026-12-02", 1, "乙", a3::ServiceType::Special, 1, 1, 8)},
        err));

    // 用空结果覆盖 2026-12-01
    CHECK(a3::replaceRecordsForDate(db, "2026-12-01", {}, err));
    const auto count1 = a3::countRecordsByDate(db, "2026-12-01", err);
    CHECK(count1.has_value() && *count1 == 0);

    const auto day1Stats =
        a3::computeDailyStatistics(a3::listRecordsByDate(db, "2026-12-01", err), "2026-12-01");
    CHECK(day1Stats.general.count == 0 && !day1Stats.general.averageStayMinutes.has_value());

    // 其他营业日不受影响
    const auto count2 = a3::countRecordsByDate(db, "2026-12-02", err);
    CHECK(count2.has_value() && *count2 == 1);
}

void testTransactionRollbackOnInsertFailure(const QTemporaryDir& tempDir) {
    const QString dbPath = tempDir.filePath(QStringLiteral("rollback.db"));
    QString err;
    QSqlDatabase db = a3::openAppDatabase(err, dbPath, QStringLiteral("conn_rollback"));
    CHECK(db.isOpen());

    const std::vector<a3::ServiceRecord> original = {
        makeRecord("2026-12-01", 1, "原客户1", a3::ServiceType::General, 0, 0, 4),
        makeRecord("2026-12-01", 2, "原客户2", a3::ServiceType::Special, 1, 1, 10),
    };
    CHECK(a3::replaceRecordsForDate(db, "2026-12-01", original, err));

    // 用 SQLite 触发器故意让编号为 2 的新记录在插入时报错，模拟中途失败
    // 真正测回滚要让数据库在第二条插入时才报错。第一条已经写过，才能看出之前的操作有没有一起撤回。
    // 这是测试用的临时库，正常保存路径不会创建这个触发器。
    QSqlQuery triggerQuery(db);
    CHECK(triggerQuery.exec(QStringLiteral(
        "CREATE TRIGGER abort_ticket_2 BEFORE INSERT ON service_records "
        "WHEN NEW.ticket_number = 2 BEGIN SELECT RAISE(ABORT, '模拟插入失败'); END")));

    const std::vector<a3::ServiceRecord> replacement = {
        makeRecord("2026-12-01", 1, "新客户1", a3::ServiceType::General, 0, 0, 2),
        makeRecord("2026-12-01", 2, "新客户2", a3::ServiceType::Special, 1, 1, 5),
    };
    CHECK(!a3::replaceRecordsForDate(db, "2026-12-01", replacement, err));
    CHECK(!err.isEmpty());

    // 回滚后数据库里必须完整保留原来的两条记录
    const auto afterFail = a3::listRecordsByDate(db, "2026-12-01", err);
    CHECK(afterFail.size() == 2);
    CHECK(afterFail[0].name == "原客户1" && afterFail[1].name == "原客户2");

    // 去掉故障触发器后重试，应当保存成功
    CHECK(triggerQuery.exec(QStringLiteral("DROP TRIGGER abort_ticket_2")));
    CHECK(a3::replaceRecordsForDate(db, "2026-12-01", replacement, err));
    const auto afterRetry = a3::listRecordsByDate(db, "2026-12-01", err);
    CHECK(afterRetry.size() == 2 && afterRetry[0].name == "新客户1");
}

void testBatchValidationRejectsBadInput(const QTemporaryDir& tempDir) {
    const QString dbPath = tempDir.filePath(QStringLiteral("batch_check.db"));
    QString err;
    QSqlDatabase db = a3::openAppDatabase(err, dbPath, QStringLiteral("conn_batch"));
    CHECK(db.isOpen());

    // 编号重复
    const std::vector<a3::ServiceRecord> dupTicket = {
        makeRecord("2026-12-01", 1, "甲", a3::ServiceType::General, 0, 0, 3),
        makeRecord("2026-12-01", 1, "乙", a3::ServiceType::General, 1, 1, 4),
    };
    CHECK(!a3::replaceRecordsForDate(db, "2026-12-01", dupTicket, err));

    // 营业日不一致
    const std::vector<a3::ServiceRecord> wrongDate = {
        makeRecord("2026-12-02", 1, "甲", a3::ServiceType::General, 0, 0, 3),
    };
    CHECK(!a3::replaceRecordsForDate(db, "2026-12-01", wrongDate, err));
}

void testUpdateRecordAndValidation(const QTemporaryDir& tempDir) {
    const QString dbPath = tempDir.filePath(QStringLiteral("update.db"));
    QString err;
    QSqlDatabase db = a3::openAppDatabase(err, dbPath, QStringLiteral("conn_update"));
    CHECK(db.isOpen());

    const auto rec = makeRecord("2026-12-01", 5, "赵明", a3::ServiceType::Special, 10, 16, 24);
    CHECK(a3::replaceRecordsForDate(db, "2026-12-01", {rec}, err));

    // 8 分钟特殊业务改成一般业务：超过一般业务 5 分钟上限，必须拦截
    a3::ServiceRecord invalidType = rec;
    invalidType.serviceType = a3::ServiceType::General;
    CHECK(!a3::updateRecord(db, "2026-12-01", 5, invalidType, err));

    // 起止时间相同：办理时长为 0，必须拦截
    a3::ServiceRecord zeroDuration = rec;
    zeroDuration.endMinute = 16;
    zeroDuration.serviceMinutes = 0;
    CHECK(!a3::updateRecord(db, "2026-12-01", 5, zeroDuration, err));

    // 合法更正：结束时间改为 20，时长为 4
    a3::ServiceRecord validUpdate = rec;
    validUpdate.endMinute = 20;
    validUpdate.serviceMinutes = 4;
    CHECK(a3::updateRecord(db, "2026-12-01", 5, validUpdate, err));

    const auto loaded = a3::findRecord(db, "2026-12-01", 5, err);
    CHECK(loaded.has_value() && *loaded->endMinute == 20 && *loaded->serviceMinutes == 4);

    // 不存在的编号更正失败
    CHECK(!a3::updateRecord(db, "2026-12-01", 999, validUpdate, err));
}

} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    QTemporaryDir tempDir;
    CHECK(tempDir.isValid());

    if (tempDir.isValid()) {
        testSaveQueryAndPersistence(tempDir);
        testOverwriteAndEmptyOverwrite(tempDir);
        testTransactionRollbackOnInsertFailure(tempDir);
        testBatchValidationRejectsBadInput(tempDir);
        testUpdateRecordAndValidation(tempDir);
    }

    if (g_failures == 0) {
        std::cout << "ALL RECORDS DB TESTS PASSED\n";
        return EXIT_SUCCESS;
    }
    std::cout << g_failures << " CHECK(S) FAILED\n";
    return EXIT_FAILURE;
}
