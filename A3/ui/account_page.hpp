// 独立版的个人资料页把显示名和改密分开提交。留意失败时的提示与成功后的账号状态。
// 相关接口：logoutRequested、displayNameChanged、saveDisplayName。

#pragma once

#include "../account/account_store.hpp"

#include <QWidget>

class QLineEdit;

namespace a3 {

class AccountPage : public QWidget {
    Q_OBJECT

public:
    AccountPage(AccountStore& store, AccountProfile profile, QWidget* parent = nullptr);

signals:
    void logoutRequested();
    void displayNameChanged(const QString& displayName);

private:
    void saveDisplayName();
    void savePassword();

    AccountStore& store_;
    AccountProfile profile_;
    QLineEdit* displayName_;
    QLineEdit* currentPassword_;
    QLineEdit* newPassword_;
    QLineEdit* confirmation_;
};

} // namespace a3
