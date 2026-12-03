// 成员 4 界面集成测试：验证主窗口页签、记录表、查询更正刷新，并支持导出截图。

#include "../records/customer_records.hpp"
#include "../records/database.hpp"
#include "../ui/main_window.hpp"
#include "../ui/records_statistics_page.hpp"

#include <QApplication>
#include <QDir>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>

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

bool hasLabelText(const QWidget* root, const QString& expected) {
    const auto labels = root->findChildren<QLabel*>();
    for (const QLabel* label : labels) {
        if (label->text() == expected) {
            return true;
        }
    }
    return false;
}

bool hasStatusContaining(const QWidget* root, const QString& fragment) {
    const auto labels = root->findChildren<QLabel*>();
    for (const QLabel* label : labels) {
        if (label->text().contains(fragment)) {
            return true;
        }
    }
    return false;
}

QPushButton* findButtonByText(const QWidget* root, const QString& text) {
    const auto buttons = root->findChildren<QPushButton*>();
    for (QPushButton* button : buttons) {
        if (button->text() == text) {
            return button;
        }
    }
    return nullptr;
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

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    QString screenshotDir;
    for (int i = 1; i + 1 < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == QStringLiteral("--screenshot")) {
            screenshotDir = QString::fromLocal8Bit(argv[i + 1]);
        }
    }

    QTemporaryDir tempDir;
    CHECK(tempDir.isValid());
    if (!tempDir.isValid()) {
        return EXIT_FAILURE;
    }

    QString err;
    QSqlDatabase db = a3::openAppDatabase(err, tempDir.filePath(QStringLiteral("ui_test.db")),
                                          QStringLiteral("conn_ui_test"));
    CHECK(db.isOpen());

    const std::vector<a3::ServiceRecord> sample = {
        makeRecord("2026-12-01", 1, "anon", a3::ServiceType::General, 0, 0, 5),
        makeRecord("2026-12-01", 2, "tomori", a3::ServiceType::Special, 1, 1, 16),
        makeRecord("2026-12-01", 3, "taki", a3::ServiceType::General, 1, 1, 3),
        makeRecord("2026-12-01", 4, "soyo", a3::ServiceType::General, 6, 6, 10),
        makeRecord("2026-12-01", 5, "rana", a3::ServiceType::Special, 10, 16, 24),
    };
    CHECK(a3::replaceRecordsForDate(db, "2026-12-01", sample, err));

    a3::MainWindow window(db);
    CHECK(window.tabWidget()->count() == 4);
    window.show();
    QApplication::processEvents();

    a3::RecordsStatisticsPage* page = window.recordsPage();
    CHECK(page != nullptr);

    auto* table = page->findChild<QTableWidget*>();
    CHECK(table != nullptr && table->rowCount() == 5);
    CHECK(table != nullptr && table->item(2, 0)->text() == QStringLiteral("003"));
    CHECK(table != nullptr && table->item(2, 1)->text() == QStringLiteral("taki"));
    CHECK(hasLabelText(page, QStringLiteral("3 人")));
    CHECK(hasLabelText(page, QStringLiteral("3.67 分钟")));
    CHECK(hasLabelText(page, QStringLiteral("2 人")));
    CHECK(hasLabelText(page, QStringLiteral("14.50 分钟")));

    if (!screenshotDir.isEmpty()) {
        QDir().mkpath(screenshotDir);
        window.grab().save(QDir(screenshotDir).filePath(QStringLiteral("01_records_overview.png")));
    }

    // 模拟在界面上查询 003 号并把结束时间从 3 改成 5，再点保存更正
    const auto spins = page->findChildren<QSpinBox*>();
    CHECK(spins.size() == 4);
    QPushButton* searchBtn = findButtonByText(page, QStringLiteral("按号查询"));
    QPushButton* saveBtn = findButtonByText(page, QStringLiteral("保存更正"));
    CHECK(searchBtn != nullptr && saveBtn != nullptr);

    if (spins.size() == 4 && searchBtn != nullptr && saveBtn != nullptr) {
        spins[0]->setValue(3);
        searchBtn->click();
        QApplication::processEvents();

        spins[3]->setValue(5);
        saveBtn->click();
        QApplication::processEvents();

        CHECK(hasLabelText(page, QStringLiteral("4.33 分钟")));
        CHECK(hasStatusContaining(page, QStringLiteral("003 更正成功")));

        if (!screenshotDir.isEmpty()) {
            window.grab().save(
                QDir(screenshotDir).filePath(QStringLiteral("02_after_correction.png")));
        }

        // 查询不存在的编号 999，应提示未找到
        spins[0]->setValue(999);
        searchBtn->click();
        QApplication::processEvents();
        CHECK(hasStatusContaining(page, QStringLiteral("未在 2026-12-01 找到取号编号 999")));
    }

    if (g_failures == 0) {
        std::cout << "ALL RECORDS UI TESTS PASSED\n";
        return EXIT_SUCCESS;
    }
    std::cout << g_failures << " CHECK(S) FAILED\n";
    return EXIT_FAILURE;
}
