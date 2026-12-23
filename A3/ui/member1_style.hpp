// 账号和录入页共用外观设置。调整颜色、间距时不需要修改账号验证与客户校验。

#pragma once

#include <QDialog>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMargins>
#include <QMessageBox>
#include <QPalette>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>
#include <QWidget>

namespace a3 {

inline constexpr QSize memberWindowSize{1040, 680};
inline constexpr QMargins memberPageMargins{22, 17, 22, 22};
inline constexpr int memberPageSpacing = 14;

inline void resizeMemberWindow(QWidget& window, const QSize& preferredSize) {
    window.ensurePolished();
    const auto* screen = window.parentWidget() ? window.parentWidget()->screen() : window.screen();
    const QSize available = screen ? screen->availableGeometry().size() - QSize(48, 48)
                                   : preferredSize;
    window.resize(preferredSize.boundedTo(available).expandedTo(window.minimumSizeHint()));
}

inline QLabel* memberPageLabel(const QString& text, const char* role) {
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setObjectName(QString::fromLatin1(role));
    return label;
}

inline void applyMemberPageStyle(QWidget& page) {
    page.setObjectName(QStringLiteral("MemberPage"));
    page.setAttribute(Qt::WA_StyledBackground);
    auto palette = page.palette();
    palette.setColor(QPalette::Window, QColor("#f1f5fa"));
    palette.setColor(QPalette::WindowText, QColor("#20314b"));
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::AlternateBase, QColor("#f5f8fc"));
    palette.setColor(QPalette::Text, QColor("#20314b"));
    palette.setColor(QPalette::Button, QColor("#edf3fb"));
    palette.setColor(QPalette::ButtonText, QColor("#204779"));
    palette.setColor(QPalette::Highlight, QColor("#d6e8ff"));
    palette.setColor(QPalette::HighlightedText, QColor("#15385f"));
    palette.setColor(QPalette::ToolTipBase, Qt::white);
    palette.setColor(QPalette::ToolTipText, QColor("#20314b"));
    palette.setColor(QPalette::PlaceholderText, QColor("#64738a"));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#64738a"));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#64738a"));
    page.setPalette(palette);
#ifdef Q_OS_WIN
    auto font = page.font();
    font.setFamilies({QStringLiteral("Microsoft YaHei UI"), QStringLiteral("Microsoft YaHei"),
                      QStringLiteral("Segoe UI")});
    page.setFont(font);
#endif
    page.setStyleSheet(QStringLiteral(R"(
        QWidget#MemberPage, QWidget#PageContent { background: #f1f5fa; }
        QWidget { color: #20314b; font-size: 14px; }
        QFrame#Card { background: white; border: 1px solid #dbe4f0; border-radius: 14px; }
        QGroupBox { background: white; border: 1px solid #dbe4f0; border-radius: 10px;
            margin-top: 12px; padding-top: 6px; }
        QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left;
            left: 12px; padding: 0 6px; color: #244467; font-weight: bold; }
        QTabWidget::pane { border: none; background: #f1f5fa; }
        QTabWidget::tab-bar { left: 22px; }
        QTabBar::tab { margin: 4px 4px 0 0; padding: 9px 15px; background: #eaf1fa;
            border-top-left-radius: 8px; border-top-right-radius: 8px; color: #244467; }
        QTabBar::tab:hover { background: #dbeaff; }
        QTabBar::tab:selected { background: #2259af; color: white; font-weight: bold; }
        QScrollArea#PageScroll { border: none; background: #f1f5fa; }
        QCalendarWidget QWidget { background: white; }
        QCalendarWidget QWidget#qt_calendar_navigationbar { background: #eaf1fa; }
        QCalendarWidget QAbstractItemView { selection-background-color: #2259af;
            selection-color: white; }
        QFrame#Brand { background: qlineargradient(x1:0,y1:0,x2:1,y2:1,
            stop:0 #132e57, stop:1 #2257a5); border-radius: 14px; }
        QLabel#BrandTitle { color: #fff; font-size: 31px; font-weight: bold; }
        QLabel#BrandCaption { color: #e0edfc; font-size: 15px; }
        QLabel#PageTitle { color: #142d50; font-size: 27px; font-weight: bold; }
        QLabel#SectionTitle { color: #142d50; font-size: 17px; font-weight: bold; }
        QLabel#Muted { color: #4e627e; }
        QLineEdit, QComboBox, QSpinBox, QDateEdit {
            color: #142d50; background: #f8fafd; border: 1px solid #cbd8e8;
            border-radius: 7px; padding: 6px 9px; min-height: 24px;
        }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDateEdit:focus {
            border-color: #2460bc; }
        QLineEdit:disabled, QComboBox:disabled, QSpinBox:disabled, QDateEdit:disabled {
            background: #f2f4f7; color: #64738a; border-color: #e1e6ed; }
        QAbstractSpinBox QLineEdit, QAbstractSpinBox QLineEdit:disabled {
            background: transparent; border: none; padding: 0; min-height: 0; }
        QComboBox QAbstractItemView { background: white; color: #142d50;
            selection-background-color: #dbeaff; selection-color: #15385f; }
        QDialog#MemberMessage { background: transparent; }
        QFrame#MessageCard { background: white; border: 1px solid #c4d5ea; border-radius: 16px; }
        QLabel#MessageTitle { color: #142d50; font-size: 20px; font-weight: bold; }
        QLabel#MessageBody { color: #4e627e; font-size: 15px; }
        QLabel#InfoMark, QLabel#WarningMark { border-radius: 20px; font-size: 21px;
            font-weight: bold; }
        QLabel#InfoMark { background: #e6f1ff; color: #2259af; }
        QLabel#WarningMark { background: #fff2df; color: #9c510e; }
        QPushButton#MessageClose { background: transparent; border: 1px solid transparent;
            color: #4e627e; border-radius: 6px; padding: 0; font-size: 20px; }
        QPushButton#MessageClose:hover, QPushButton#MessageClose:focus {
            background: #edf3fb; border-color: #dbe4f0; }
        QFileDialog QListView, QFileDialog QTreeView, QMenu {
            color: #20314b; background: white; border: 1px solid #dbe4f0;
            selection-background-color: #d6e8ff; selection-color: #15385f; }
        QMenu::item { padding: 6px 20px; }
        QToolTip { background: white; color: #20314b; border: 1px solid #cbd8e8; padding: 4px; }
        QPushButton { background: #edf3fb; color: #204779; border: 1px solid #cfdef0;
            border-radius: 7px; padding: 7px 13px; min-height: 21px; }
        QPushButton:hover { background: #e1edfc; }
        QPushButton:focus { border: 1px solid #133d7b; }
        QPushButton#Primary { background: #2259af; color: white; border-color: #2259af;
            font-weight: bold; }
        QPushButton#Primary:hover { background: #194a99; }
        QPushButton#Primary:focus { border-color: #0a2146; }
        QPushButton:disabled, QPushButton#Primary:disabled {
            background: #f2f4f7; color: #64738a; border-color: #e1e6ed; }
        QTableWidget { background: white; alternate-background-color: #f5f8fc;
            border: 1px solid #dbe4f0; border-radius: 8px; }
        QTableWidget::item { padding: 5px 8px; }
        QTableWidget::item:selected { background: #d6e8ff; color: #15385f; }
        QHeaderView::section { background: #eaf1fa; color: #244467; border: none;
            padding: 8px; font-weight: bold; }
    )"));
}

inline bool showMemberMessage(QWidget* parent, QMessageBox::Icon icon, const QString& title,
                              const QString& text, const QString& confirmAction = {}) {
    QDialog message(parent, Qt::Dialog | Qt::FramelessWindowHint);
    message.setWindowTitle(title);
    message.setAttribute(Qt::WA_TranslucentBackground);
    auto* card = new QFrame(&message);
    card->setObjectName(QStringLiteral("MessageCard"));
    auto* content = new QVBoxLayout(card);
    content->setContentsMargins(22, 20, 22, 18);
    content->setSpacing(14);

    const bool warning = icon == QMessageBox::Warning || icon == QMessageBox::Critical;
    auto* mark = memberPageLabel(warning ? QStringLiteral("!") : QStringLiteral("i"),
                                 warning ? "WarningMark" : "InfoMark");
    mark->setFixedSize(40, 40);
    mark->setAlignment(Qt::AlignCenter);
    auto* close = new QPushButton(QStringLiteral("×"), card);
    close->setObjectName(QStringLiteral("MessageClose"));
    close->setAccessibleName(QStringLiteral("关闭提示"));
    close->setFixedSize(30, 30);
    auto* heading = new QHBoxLayout;
    heading->setSpacing(12);
    heading->addWidget(mark);
    auto* titleLabel = memberPageLabel(title, "MessageTitle");
    titleLabel->setWordWrap(true);
    heading->addWidget(titleLabel, 1);
    heading->addWidget(close, 0, Qt::AlignTop);
    content->addLayout(heading);

    auto* body = memberPageLabel(text, "MessageBody");
    body->setWordWrap(true);
    body->setTextInteractionFlags(Qt::TextSelectableByMouse);
    content->addWidget(body);
    const bool asksForConfirmation = !confirmAction.isEmpty();
    auto* confirm = new QPushButton(asksForConfirmation ? confirmAction : QStringLiteral("确定"), card);
    confirm->setObjectName(QStringLiteral("Primary"));
    confirm->setMinimumWidth(86);
    auto* actions = new QHBoxLayout;
    actions->addStretch();
    actions->addWidget(confirm);
    auto* defaultButton = confirm;
    if (asksForConfirmation) {
        auto* cancel = new QPushButton(QStringLiteral("取消"), card);
        cancel->setMinimumWidth(86);
        actions->addWidget(cancel);
        confirm->setAutoDefault(false);
        defaultButton = cancel;
        QObject::connect(cancel, &QPushButton::clicked, &message, &QDialog::reject);
    }
    defaultButton->setDefault(true);
    content->addLayout(actions);

    auto* layout = new QVBoxLayout(&message);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(card);
    applyMemberPageStyle(message);
    message.setObjectName(QStringLiteral("MemberMessage"));
    message.ensurePolished();
    titleLabel->ensurePolished();
    body->ensurePolished();
    // 短提示保持紧凑，较长的内容换行显示。
    const int headingWidth = titleLabel->sizeHint().width() + mark->width() + close->width() +
                             2 * heading->spacing();
    const int textWidth = body->fontMetrics().horizontalAdvance(text);
    const auto margins = content->contentsMargins();
    const int preferredWidth = qBound(300, qMax(headingWidth, textWidth) +
                                               margins.left() + margins.right(), 440);
    const auto* screen = parent ? parent->screen() : message.screen();
    const int width = screen ? qMin(preferredWidth, screen->availableGeometry().width() - 48)
                             : preferredWidth;
    message.setFixedWidth(qMax(width, message.minimumSizeHint().width()));
    message.resize(message.width(), qMax(message.minimumSizeHint().height(),
                                        layout->totalHeightForWidth(message.width())));
    QObject::connect(close, &QPushButton::clicked, &message, &QDialog::reject);
    QObject::connect(confirm, &QPushButton::clicked, &message, &QDialog::accept);
    defaultButton->setFocus();
    return message.exec() == QDialog::Accepted;
}

} // namespace a3
