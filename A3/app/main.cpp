// 独立银行程序从这里启动。先准备应用和数据库，再把登录成功后的页面接起来。

#include "../account/account_flow.hpp"
#include "../records/database.hpp"
#include "../ui/account_page.hpp"
#include "../ui/bank_simulation_page.hpp"
#include "../ui/customer_input_page.hpp"
#include "../ui/main_window.hpp"
#include "../ui/member1_style.hpp"
#include "../ui/records_statistics_page.hpp"

#include <QApplication>
#include <QMessageBox>
#include <QObject>
#include <QString>
#include <QTabWidget>

#include <cstdlib>
#include <memory>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("A3Bank"));
    QApplication::setApplicationName(QStringLiteral("A3BankSimulation"));

    QString dbError;
    QSqlDatabase database = a3::openAppDatabase(dbError);
    if (!database.isOpen()) {
        a3::showMemberMessage(nullptr, QMessageBox::Critical, QStringLiteral("数据库启动失败"),
                              QStringLiteral("无法打开或初始化本地数据库：\n%1").arg(dbError));
        return EXIT_FAILURE;
    }

    a3::AccountFlow accountFlow(
        database,
        [database](std::unique_ptr<a3::AccountPage> accountPage) -> std::unique_ptr<QWidget> {
            auto* inputPage = new a3::CustomerInputPage();
            auto* simulationPage = new a3::BankSimulationPage();
            a3::MainWindow::Pages pages{inputPage, simulationPage, accountPage.release()};
            auto window = std::make_unique<a3::MainWindow>(database, pages);

            // 客户录入页的列表变化时同步给模拟页；模拟页请求保存时把营业日与记录交给记录与统计页。
            a3::MainWindow* windowPointer = window.get();
            QObject::connect(inputPage, &a3::CustomerInputPage::customersChanged, simulationPage,
                             [inputPage, simulationPage]() {
                                 simulationPage->setCustomers(inputPage->customers());
                             });
            simulationPage->setCustomers(inputPage->customers());
            QObject::connect(simulationPage, &a3::BankSimulationPage::saveRequested, windowPointer,
                             [windowPointer, simulationPage]() {
                                 if (!simulationPage->hasResult()) {
                                     return;
                                 }
                                 const a3::SimulationResult& result = simulationPage->result();
                                 if (windowPointer->recordsPage()->saveSimulationResults(
                                         result.businessDate, result.records)) {
                                     // 保存成功后切到记录与统计页，直接展示新保存的记录与统计结果。
                                     windowPointer->tabWidget()->setCurrentWidget(
                                         windowPointer->recordsPage());
                                 }
                             });
            return window;
        });

    QString flowError;
    if (!accountFlow.start(flowError)) {
        a3::showMemberMessage(nullptr, QMessageBox::Critical, QStringLiteral("账号流程启动失败"),
                              QStringLiteral("无法启动登录或注册界面：\n%1").arg(flowError));
        return EXIT_FAILURE;
    }

    return app.exec();
}
