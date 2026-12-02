#include "account_flow.hpp"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <utility>

namespace a3 {

AccountFlow::AccountFlow(const QSqlDatabase& database, MainWindowFactory createMainWindow)
    : store_(database),
      createMainWindow_(std::move(createMainWindow)),
      loginWindow_(std::make_unique<QWidget>()),
      username_(new QLineEdit(loginWindow_.get())),
      password_(new QLineEdit(loginWindow_.get())) {
    loginWindow_->setWindowTitle(QStringLiteral("银行业务模拟 · 登录"));
    loginWindow_->setMinimumWidth(360);
    password_->setEchoMode(QLineEdit::Password);
    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("用户名"), username_);
    form->addRow(QStringLiteral("密码"), password_);

    auto* login = new QPushButton(QStringLiteral("登录"), loginWindow_.get());
    auto* registerButton = new QPushButton(QStringLiteral("注册"), loginWindow_.get());
    auto* actions = new QHBoxLayout;
    actions->addStretch();
    actions->addWidget(registerButton);
    actions->addWidget(login);
    auto* layout = new QVBoxLayout(loginWindow_.get());
    layout->addLayout(form);
    layout->addLayout(actions);

    connect(login, &QPushButton::clicked, this, &AccountFlow::signIn);
    connect(password_, &QLineEdit::returnPressed, this, &AccountFlow::signIn);
    connect(registerButton, &QPushButton::clicked, this, &AccountFlow::showRegistration);
}

bool AccountFlow::start(QString& error) {
    if (!createMainWindow_) {
        error = QStringLiteral("缺少创建业务主窗口的入口");
        return false;
    }
    if (!store_.initialize(error)) {
        return false;
    }
    if (!mainWindow_) {
        loginWindow_->show();
    }
    return true;
}

void AccountFlow::showRegistration() {
    QDialog dialog(loginWindow_.get());
    dialog.setWindowTitle(QStringLiteral("注册账号"));
    auto* username = new QLineEdit(username_->text(), &dialog);
    auto* password = new QLineEdit(&dialog);
    auto* confirmation = new QLineEdit(&dialog);
    password->setEchoMode(QLineEdit::Password);
    confirmation->setEchoMode(QLineEdit::Password);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("注册"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    auto* form = new QFormLayout(&dialog);
    form->addRow(QStringLiteral("用户名"), username);
    form->addRow(QStringLiteral("密码"), password);
    form->addRow(QStringLiteral("确认密码"), confirmation);
    form->addRow(buttons);

    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        QString error;
        if (store_.registerAccount(username->text(), password->text(), confirmation->text(), error)) {
            dialog.accept();
        } else {
            QMessageBox::warning(&dialog, QStringLiteral("注册失败"), error);
        }
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
        username_->setText(username->text().trimmed());
        password_->clear();
        password_->setFocus();
        QMessageBox::information(loginWindow_.get(), QStringLiteral("注册成功"),
                                 QStringLiteral("请使用刚注册的账号登录"));
    }
}

void AccountFlow::signIn() {
    if (mainWindow_) {
        return;
    }
    AccountProfile profile;
    QString error;
    const bool authenticated = store_.login(username_->text(), password_->text(), profile, error);
    password_->clear();
    if (!authenticated) {
        QMessageBox::warning(loginWindow_.get(), QStringLiteral("登录失败"), error);
        return;
    }
    auto accountPage = std::make_unique<AccountPage>(store_, std::move(profile));
    // 等按钮的信号处理完成后再销毁页面。
    connect(accountPage.get(), &AccountPage::logoutRequested,
            this, &AccountFlow::signOut, Qt::QueuedConnection);
    mainWindow_ = createMainWindow_(std::move(accountPage));
    if (!mainWindow_) {
        QMessageBox::warning(loginWindow_.get(), QStringLiteral("无法打开主窗口"),
                             QStringLiteral("请检查业务主窗口的初始化"));
        return;
    }
    mainWindow_->setAttribute(Qt::WA_DeleteOnClose, false);
    mainWindow_->show();
    loginWindow_->hide();
}

void AccountFlow::signOut() {
    if (!mainWindow_) {
        return;
    }
    username_->clear();
    password_->clear();
    loginWindow_->show();
    username_->setFocus();
    mainWindow_.reset();
}

} // namespace a3
