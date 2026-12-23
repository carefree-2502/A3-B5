// 独立版的个人资料页把显示名和改密分开提交。留意失败时的提示与成功后的账号状态。

#include "account_page.hpp"
#include "member1_style.hpp"

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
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
    applyMemberPageStyle(*this);
    auto* profileGroup = new QFrame(this);
    profileGroup->setObjectName(QStringLiteral("Card"));
    auto* profileForm = new QFormLayout(profileGroup);
    profileForm->setContentsMargins(18, 16, 18, 18);
    profileForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    profileForm->setVerticalSpacing(9);
    profileForm->addRow(memberPageLabel(QStringLiteral("个人资料"), "SectionTitle"));
    auto* username = new QLabel(profile_.username, profileGroup);
    username->setTextFormat(Qt::PlainText);
    profileForm->addRow(QStringLiteral("用户名"), username);
    profileForm->addRow(QStringLiteral("显示名称"), displayName_);
    auto* saveName = new QPushButton(QStringLiteral("保存资料"), profileGroup);
    saveName->setObjectName(QStringLiteral("Primary"));
    profileForm->addRow(saveName);

    auto* passwordGroup = new QFrame(this);
    passwordGroup->setObjectName(QStringLiteral("Card"));
    auto* passwordForm = new QFormLayout(passwordGroup);
    passwordForm->setContentsMargins(18, 16, 18, 18);
    passwordForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    passwordForm->setVerticalSpacing(9);
    passwordForm->addRow(memberPageLabel(QStringLiteral("修改密码"), "SectionTitle"));
    for (auto* field : {currentPassword_, newPassword_, confirmation_}) {
        field->setEchoMode(QLineEdit::Password);
    }
    passwordForm->addRow(QStringLiteral("原密码"), currentPassword_);
    passwordForm->addRow(QStringLiteral("新密码"), newPassword_);
    passwordForm->addRow(QStringLiteral("确认新密码"), confirmation_);
    auto* changePassword = new QPushButton(QStringLiteral("保存新密码"), passwordGroup);
    changePassword->setObjectName(QStringLiteral("Primary"));
    passwordForm->addRow(changePassword);

    auto* logout = new QPushButton(QStringLiteral("退出登录"), this);
    auto* heading = new QHBoxLayout;
    heading->addWidget(memberPageLabel(QStringLiteral("个人账号"), "PageTitle"));
    heading->addStretch();
    heading->addWidget(logout);
    auto* cards = new QHBoxLayout;
    cards->setSpacing(14);
    cards->addWidget(profileGroup, 1);
    cards->addWidget(passwordGroup, 1);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(memberPageMargins);
    layout->setSpacing(memberPageSpacing);
    layout->addLayout(heading);
    layout->addLayout(cards);
    layout->addStretch();

    connect(saveName, &QPushButton::clicked, this, &AccountPage::saveDisplayName);
    connect(changePassword, &QPushButton::clicked, this, &AccountPage::savePassword);
    connect(logout, &QPushButton::clicked, this, &AccountPage::logoutRequested);
}

void AccountPage::saveDisplayName() {
    QString error;
    if (!store_.updateDisplayName(profile_, displayName_->text(), error)) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("保存失败"), error);
        return;
    }
    displayName_->setText(profile_.displayName);
    emit displayNameChanged(profile_.displayName);
    showMemberMessage(this, QMessageBox::Information, QStringLiteral("个人资料"),
                      QStringLiteral("显示名称已更新"));
}

void AccountPage::savePassword() {
    QString error;
    const bool saved = store_.changePassword(profile_.username, currentPassword_->text(),
                                             newPassword_->text(), confirmation_->text(), error);
    currentPassword_->clear();
    newPassword_->clear();
    confirmation_->clear();
    if (!saved) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("修改密码失败"), error);
        return;
    }
    showMemberMessage(this, QMessageBox::Information, QStringLiteral("修改密码"),
                      QStringLiteral("密码已更新"));
}

} // namespace a3
