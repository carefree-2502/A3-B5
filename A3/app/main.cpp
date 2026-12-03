// A3 银行业务模拟程序入口：初始化数据库、登录流程与业务主窗口。

#include "../account/account_flow.hpp"
#include "../records/database.hpp"
#include "../ui/account_page.hpp"
#include "../ui/customer_input_page.hpp"
#include "../ui/main_window.hpp"

#include <QApplication>
#include <QMessageBox>
#include <QString>

#include <cstdlib>
#include <memory>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("A3Bank"));
    QApplication::setApplicationName(QStringLiteral("A3BankSimulation"));

    QString dbError;
    QSqlDatabase database = a3::openAppDatabase(dbError);
    if (!database.isOpen()) {
        QMessageBox::critical(nullptr, QStringLiteral("数据库启动失败"),
                              QStringLiteral("无法打开或初始化本地数据库：\n%1").arg(dbError));
        return EXIT_FAILURE;
    }

    a3::AccountFlow accountFlow(
        database,
        [database](std::unique_ptr<a3::AccountPage> accountPage) -> std::unique_ptr<QWidget> {
            auto* inputPage = new a3::CustomerInputPage();
            a3::MainWindow::Pages pages{inputPage, nullptr, accountPage.release()};
            return std::make_unique<a3::MainWindow>(database, pages);
        });

    QString flowError;
    if (!accountFlow.start(flowError)) {
        QMessageBox::critical(nullptr, QStringLiteral("账号流程启动失败"),
                              QStringLiteral("无法启动登录或注册界面：\n%1").arg(flowError));
        return EXIT_FAILURE;
    }

    return app.exec();
}
