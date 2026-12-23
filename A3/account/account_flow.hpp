// 这是独立版的界面流程。Studio 用 A3Controller 调同一个 AccountStore。
// 实现细节见同目录 account_flow.cpp。

#pragma once

#include "account_store.hpp"
#include "../ui/account_page.hpp"

#include <QObject>

#include <functional>
#include <memory>

class QLineEdit;

namespace a3 {

class AccountFlow : public QObject {
public:
    // 工厂将个人账号页嵌入主窗口后返回该窗口，失败时返回空指针。
    using MainWindowFactory = std::function<std::unique_ptr<QWidget>(std::unique_ptr<AccountPage>)>;

    AccountFlow(const QSqlDatabase& database, MainWindowFactory createMainWindow);
    bool start(QString& error);

private:
    void showRegistration();
    void signIn();
    void signOut();

    AccountStore store_;
    MainWindowFactory createMainWindow_;
    std::unique_ptr<QWidget> loginWindow_;
    std::unique_ptr<QWidget> mainWindow_;
    QLineEdit* username_;
    QLineEdit* password_;
};

} // namespace a3
