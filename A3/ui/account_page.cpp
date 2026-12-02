#include "account_page.hpp"

#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <utility>

namespace a3 {

AccountPage::AccountPage(AccountStore& store, AccountProfile profile, QWidget* parent)
    : QWidget(parent),
      store_(store),
      profile_(std::move(profile)),
      displayName_(new QLineEdit(profile_.displayName, this)),
      currentPassword_(new QLineEdit(this)),
      newPassword_(new QLineEdit(this)),
      confirmation_(new QLineEdit(this)) {
    auto* profileGroup = new QGroupBox(QStringLiteral("个人资料"), this);
    auto* profileForm = new QFormLayout(profileGroup);
    auto* username = new QLabel(profile_.username, profileGroup);
    username->setTextFormat(Qt::PlainText);
    profileForm->addRow(QStringLiteral("用户名"), username);
    profileForm->addRow(QStringLiteral("显示名称"), displayName_);
    auto* saveName = new QPushButton(QStringLiteral("保存资料"), profileGroup);
    profileForm->addRow(saveName);

    auto* passwordGroup = new QGroupBox(QStringLiteral("修改密码"), this);
    auto* passwordForm = new QFormLayout(passwordGroup);
    for (auto* field : {currentPassword_, newPassword_, confirmation_}) {
        field->setEchoMode(QLineEdit::Password);
    }
    passwordForm->addRow(QStringLiteral("原密码"), currentPassword_);
    passwordForm->addRow(QStringLiteral("新密码"), newPassword_);
    passwordForm->addRow(QStringLiteral("确认新密码"), confirmation_);
    auto* changePassword = new QPushButton(QStringLiteral("保存新密码"), passwordGroup);
    passwordForm->addRow(changePassword);

    auto* logout = new QPushButton(QStringLiteral("退出登录"), this);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(profileGroup);
    layout->addWidget(passwordGroup);
    layout->addWidget(logout, 0, Qt::AlignLeft);
    layout->addStretch();

    connect(saveName, &QPushButton::clicked, this, &AccountPage::saveDisplayName);
    connect(changePassword, &QPushButton::clicked, this, &AccountPage::savePassword);
    connect(logout, &QPushButton::clicked, this, &AccountPage::logoutRequested);
}

void AccountPage::saveDisplayName() {
    QString error;
    if (!store_.updateDisplayName(profile_, displayName_->text(), error)) {
        QMessageBox::warning(this, QStringLiteral("保存失败"), error);
        return;
    }
    displayName_->setText(profile_.displayName);
    emit displayNameChanged(profile_.displayName);
    QMessageBox::information(this, QStringLiteral("个人资料"), QStringLiteral("显示名称已更新"));
}

void AccountPage::savePassword() {
    QString error;
    const bool saved = store_.changePassword(profile_.username, currentPassword_->text(),
                                             newPassword_->text(), confirmation_->text(), error);
    currentPassword_->clear();
    newPassword_->clear();
    confirmation_->clear();
    if (!saved) {
        QMessageBox::warning(this, QStringLiteral("修改密码失败"), error);
        return;
    }
    QMessageBox::information(this, QStringLiteral("修改密码"), QStringLiteral("密码已更新"));
}

} // namespace a3
