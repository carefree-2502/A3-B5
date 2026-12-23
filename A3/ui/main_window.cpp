// 独立版的页签在这里连接。客户名单从录入送到模拟，模拟结束的结果再送去保存和统计。

#include "main_window.hpp"

#include "member1_style.hpp"
#include "records_statistics_page.hpp"

#include <QLabel>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>

#include <utility>

namespace a3 {
namespace {

// 队友模块尚未合入主线时展示的占位页，避免主窗口出现空白标签。
QWidget* createPlaceholderPage(const QString& title, const QString& description, QWidget* parent) {
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);

    auto* titleLabel = new QLabel(title, page);
    titleLabel->setAlignment(Qt::AlignCenter);

    auto* descLabel = new QLabel(description, page);
    descLabel->setAlignment(Qt::AlignCenter);
    descLabel->setWordWrap(true);

    layout->addStretch();
    layout->addWidget(titleLabel);
    layout->addWidget(descLabel);
    layout->addStretch();
    return page;
}

} // namespace

MainWindow::MainWindow(QSqlDatabase database, QWidget* parent)
    : MainWindow(std::move(database), Pages{}, parent) {}

MainWindow::MainWindow(QSqlDatabase database, const Pages& pages, QWidget* parent)
    : QMainWindow(parent), tabs_(new QTabWidget(this)),
      recordsPage_(new RecordsStatisticsPage(std::move(database), this)) {
    setWindowTitle(QStringLiteral("A3 银行业务模拟系统"));
    applyMemberPageStyle(*this);
    setCentralWidget(tabs_);

    QWidget* inputTab = pages.customerInputPage != nullptr
                            ? pages.customerInputPage
                            : createPlaceholderPage(
                                  QStringLiteral("客户录入页"),
                                  QStringLiteral("等待成员 1 客户录入模块合入主线后接入。"), tabs_);
    QWidget* simulationTab =
        pages.simulationPage != nullptr
            ? pages.simulationPage
            : createPlaceholderPage(QStringLiteral("银行模拟页"),
                                    QStringLiteral("等待成员 3 模拟与叫号页面合入主线后接入。"),
                                    tabs_);
    QWidget* accountTab =
        pages.accountPage != nullptr
            ? pages.accountPage
            : createPlaceholderPage(QStringLiteral("个人账号页"),
                                    QStringLiteral("等待成员 1 账号流程合入主线后接入。"), tabs_);

    tabs_->addTab(inputTab, QStringLiteral("客户录入"));
    tabs_->addTab(simulationTab, QStringLiteral("银行模拟"));
    tabs_->addTab(recordsPage_, QStringLiteral("记录与统计"));
    tabs_->addTab(accountTab, QStringLiteral("个人账号"));

    // 当只有「记录与统计」已接入时，默认切到该页签，方便启动后直接查看。
    if (pages.customerInputPage == nullptr && pages.simulationPage == nullptr) {
        tabs_->setCurrentWidget(recordsPage_);
    }
    resizeMemberWindow(*this, memberWindowSize);
}

RecordsStatisticsPage* MainWindow::recordsPage() const {
    return recordsPage_;
}

QTabWidget* MainWindow::tabWidget() const {
    return tabs_;
}

} // namespace a3
