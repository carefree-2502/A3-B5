// 登录、注册和退出在这里切换窗口。登录成功才创建业务界面，退出后要回到登录入口。

#include "account_flow.hpp"
#include "../ui/member1_style.hpp"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QStyleHints>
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
    applyMemberPageStyle(*loginWindow_);
    username_->setPlaceholderText(QStringLiteral("输入用户名"));
    password_->setPlaceholderText(QStringLiteral("输入密码"));
    password_->setEchoMode(QLineEdit::Password);
    auto* form = new QFormLayout;
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    form->setVerticalSpacing(9);
    form->addRow(QStringLiteral("用户名"), username_);
    form->addRow(QStringLiteral("密码"), password_);

    auto* login = new QPushButton(QStringLiteral("登录"), loginWindow_.get());
    auto* registerButton = new QPushButton(QStringLiteral("注册"), loginWindow_.get());
    login->setObjectName(QStringLiteral("Primary"));
    auto* actions = new QHBoxLayout;
    actions->addWidget(login, 2);
    actions->addWidget(registerButton, 1);

    auto* brand = new QFrame;
    brand->setObjectName(QStringLiteral("Brand"));
    auto* brandLayout = new QVBoxLayout(brand);
    brandLayout->setContentsMargins(28, 26, 24, 26);
    brandLayout->addStretch();
    brandLayout->addWidget(memberPageLabel(QStringLiteral("银行业务\n模拟系统"), "BrandTitle"));
    brandLayout->addSpacing(12);
    auto* caption = memberPageLabel(QStringLiteral("录入客户、模拟窗口排队\n查看办理记录与统计"), "BrandCaption");
    brandLayout->addWidget(caption);
    brandLayout->addStretch();

    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(27, 24, 27, 24);
    cardLayout->addStretch();
    cardLayout->addWidget(memberPageLabel(QStringLiteral("账号登录"), "PageTitle"));
    cardLayout->addSpacing(12);
    cardLayout->addLayout(form);
    cardLayout->addSpacing(12);
    cardLayout->addLayout(actions);
    cardLayout->addStretch();

    auto* layout = new QHBoxLayout(loginWindow_.get());
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(16);
    layout->addWidget(brand, 4);
    layout->addWidget(card, 5);
    resizeMemberWindow(*loginWindow_, memberWindowSize);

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
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    // 从账号页启动整个程序时，菜单、窗口标题栏也使用应用的浅色主题。
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);
#endif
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
    buttons->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("Primary"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    auto* form = new QFormLayout(&dialog);
    form->setContentsMargins(24, 22, 24, 22);
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    form->setVerticalSpacing(9);
    form->addRow(memberPageLabel(QStringLiteral("创建账号"), "PageTitle"));
    form->addRow(QStringLiteral("用户名"), username);
    form->addRow(QStringLiteral("密码"), password);
    form->addRow(QStringLiteral("确认密码"), confirmation);
    form->addRow(buttons);
    applyMemberPageStyle(dialog);
    resizeMemberWindow(dialog, QSize(400, 340));

    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        QString error;
        if (store_.registerAccount(username->text(), password->text(), confirmation->text(), error)) {
            dialog.accept();
        } else {
            showMemberMessage(&dialog, QMessageBox::Warning, QStringLiteral("注册失败"), error);
        }
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
        username_->setText(username->text().trimmed());
        password_->clear();
        password_->setFocus();
        showMemberMessage(loginWindow_.get(), QMessageBox::Information, QStringLiteral("注册成功"),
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
        showMemberMessage(loginWindow_.get(), QMessageBox::Warning, QStringLiteral("登录失败"),
                          error);
        return;
    }
    auto accountPage = std::make_unique<AccountPage>(store_, std::move(profile));
    // 等按钮的信号处理完成后再销毁页面。
    connect(accountPage.get(), &AccountPage::logoutRequested,
            this, &AccountFlow::signOut, Qt::QueuedConnection);
    mainWindow_ = createMainWindow_(std::move(accountPage));
    if (!mainWindow_) {
        showMemberMessage(loginWindow_.get(), QMessageBox::Warning,
                          QStringLiteral("无法打开主窗口"),
                          QStringLiteral("请检查业务主窗口的初始化"));
        return;
    }
    mainWindow_->setAttribute(Qt::WA_DeleteOnClose, false);
    mainWindow_->setGeometry(loginWindow_->normalGeometry());
    mainWindow_->setWindowState(loginWindow_->windowState() & Qt::WindowMaximized);
    mainWindow_->show();
    loginWindow_->hide();
}

void AccountFlow::signOut() {
    if (!mainWindow_) {
        return;
    }
    username_->clear();
    password_->clear();
    loginWindow_->setGeometry(mainWindow_->normalGeometry());
    loginWindow_->setWindowState(mainWindow_->windowState() & Qt::WindowMaximized);
    loginWindow_->show();
    username_->setFocus();
    mainWindow_.reset();
}

} // namespace a3
