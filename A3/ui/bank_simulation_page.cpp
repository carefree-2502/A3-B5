#include "bank_simulation_page.hpp"

#include "member1_style.hpp"
#include "member2_waiting_queue_panel.hpp"

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QColor>
#include <QComboBox>
#include <QCursor>
#include <QDate>
#include <QDateEdit>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QVariant>
#include <QVBoxLayout>

#include <utility>

namespace a3 {
namespace {

// 播放速度：每个模拟分钟对应的真实毫秒数，可在页面上切换。
constexpr int slowIntervalMs = 350;
constexpr int normalIntervalMs = 150;
constexpr int fastIntervalMs = 60;

// 空档分钟最多逐分钟走这么多格，剩下的直接快进，避免长空档把页面拖慢。
constexpr int maxAnimatedGapMinutes = 8;

// 界面上的窗口数上限只用于防止误操作，模拟引擎自己的校验上限更大。
constexpr int maxWindowSpinValue = 20;

// 号码至少补齐三位：1 -> 001，超过 999 时完整显示。
QString formatTicket(int number) {
    return QString::number(number).rightJustified(3, QChar('0'));
}

// 把「距 08:00 的分钟数」显示成 HH:mm；结束时间可以晚于 20:00。
QString formatMinute(int minute) {
    const int totalMinutes = SimulationConfig::openingHour * 60 + minute;
    return QStringLiteral("%1:%2")
        .arg(totalMinutes / 60, 2, 10, QChar('0'))
        .arg(totalMinutes % 60, 2, 10, QChar('0'));
}

// 白底圆角卡片：把设置、当前时间、窗口等区域分开，和成员 1 的页面保持同一套视觉。
QFrame* createCard(QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("Card"));
    return card;
}

} // namespace

BankSimulationPage::BankSimulationPage(QWidget* parent)
    : QWidget(parent) {
    setupUi();
    refreshWindowChip();
    refreshClock();
    refreshWindowTable();
    refreshQueues();
    refreshCustomerSummary();
    statusLabel_->setText(
        QStringLiteral("尚未开始模拟：选择营业日与窗口数后点击「开始模拟」。"));
}

void BankSimulationPage::setupUi() {
    applyMemberPageStyle(*this);
    // 在共用页面样式上追加本页专用外观：卡片、徽标、大号时钟与空态提示。
    setStyleSheet(styleSheet() + QStringLiteral(R"(
        QFrame#Card { background: white; border: 1px solid #dbe4f0; border-radius: 14px; }
        QGroupBox { background: white; border: 1px solid #dbe4f0; border-radius: 14px;
            margin-top: 14px; padding: 12px; }
        QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left;
            left: 16px; padding: 0 8px; color: #244467; font-weight: bold; }
        QLabel#Chip { background: #e8f1fe; color: #2a5b9e; border: 1px solid #cfe0f8;
            border-radius: 11px; padding: 3px 12px; font-size: 13px; }
        QLabel#Clock { color: #142d50; font-size: 34px; font-weight: bold; }
        QLabel#EmptyHint { color: #64738a; }
        QTableWidget { border: 1px solid #dbe4f0; border-radius: 10px; }
        QScrollArea#PageScroll { background: transparent; border: none; }
        QSpinBox { padding: 0 8px; min-height: 34px; selection-background-color: #d6e8ff;
            selection-color: #15385f; }
        QPushButton#StepButton { background: #f2f7fd; border: 1px solid #cbd8e8;
            border-radius: 7px; color: #2a5b9e; font-size: 18px; font-weight: bold;
            padding: 0; }
        QPushButton#StepButton:hover { background: #e3eefc; }
        QPushButton#StepButton:disabled { background: #f2f4f7; color: #9aa8ba;
            border-color: #e1e6ed; }
    )"));

    auto* title = memberPageLabel(QStringLiteral("银行模拟"), "PageTitle");
    subtitleLabel_ = memberPageLabel(
        QStringLiteral("营业时间 08:00–20:00（共 720 分钟）· 一般业务 1–5 分钟 · "
                       "特殊业务 1–15 分钟 · 特殊窗口也能办理一般业务"),
        "Muted");
    subtitleLabel_->setWordWrap(true);

    windowChip_ = memberPageLabel(QString(), "Chip");
    customerChip_ = memberPageLabel(QString(), "Chip");
    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(10);
    titleRow->addWidget(title);
    titleRow->addStretch();
    titleRow->addWidget(windowChip_);
    titleRow->addWidget(customerChip_);

    // 模拟设置卡片：营业日 + 两个窗口数，运行中整体锁定。
    auto* settingsCard = createCard(this);
    auto* settingsLayout = new QHBoxLayout(settingsCard);
    settingsLayout->setContentsMargins(18, 14, 18, 14);
    settingsLayout->setSpacing(10);

    dateEdit_ = new QDateEdit(QDate::currentDate(), settingsCard);
    dateEdit_->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    dateEdit_->setCalendarPopup(true);
    dateEdit_->setFixedHeight(36);
    dateEdit_->setToolTip(
        QStringLiteral("一次模拟对应一个营业日；保存时若当天已有记录会先确认是否覆盖。"));

    // 窗口数用「− [数值] +」自绘按钮组：QSpinBox 内置上下按钮被样式表接管后不会画箭头，
    // 这样既保留 QSpinBox 的输入/范围校验，又能保证外观一致。
    auto makeCountGroup = [settingsCard](QSpinBox* spin, QPushButton*& minusButton,
                                         QPushButton*& plusButton) {
        auto* group = new QWidget(settingsCard);
        auto* groupLayout = new QHBoxLayout(group);
        groupLayout->setContentsMargins(0, 0, 0, 0);
        groupLayout->setSpacing(6);

        minusButton = new QPushButton(QStringLiteral("−"), group);
        plusButton = new QPushButton(QStringLiteral("+"), group);
        for (QPushButton* button : {minusButton, plusButton}) {
            button->setObjectName(QStringLiteral("StepButton"));
            button->setFixedSize(30, 36);
            button->setCursor(Qt::PointingHandCursor);
        }

        groupLayout->addWidget(minusButton);
        groupLayout->addWidget(spin);
        groupLayout->addWidget(plusButton);
        return group;
    };

    generalWindowSpin_ = new QSpinBox(settingsCard);
    generalWindowSpin_->setRange(0, maxWindowSpinValue);
    generalWindowSpin_->setValue(3);
    generalWindowSpin_->setButtonSymbols(QAbstractSpinBox::NoButtons);
    generalWindowSpin_->setFixedSize(64, 36);
    generalWindowSpin_->setToolTip(QStringLiteral("一般窗口数可以为 0。"));

    specialWindowSpin_ = new QSpinBox(settingsCard);
    specialWindowSpin_->setRange(1, maxWindowSpinValue);
    specialWindowSpin_->setValue(1);
    specialWindowSpin_->setButtonSymbols(QAbstractSpinBox::NoButtons);
    specialWindowSpin_->setFixedSize(64, 36);
    specialWindowSpin_->setToolTip(
        QStringLiteral("特殊窗口数至少为 1；特殊窗口也能办理一般业务。"));

    QPushButton* generalMinus = nullptr;
    QPushButton* generalPlus = nullptr;
    QPushButton* specialMinus = nullptr;
    QPushButton* specialPlus = nullptr;
    generalCountGroup_ = makeCountGroup(generalWindowSpin_, generalMinus, generalPlus);
    specialCountGroup_ = makeCountGroup(specialWindowSpin_, specialMinus, specialPlus);

    connect(generalMinus, &QPushButton::clicked, this,
            [this]() { generalWindowSpin_->stepDown(); });
    connect(generalPlus, &QPushButton::clicked, this,
            [this]() { generalWindowSpin_->stepUp(); });
    connect(specialMinus, &QPushButton::clicked, this,
            [this]() { specialWindowSpin_->stepDown(); });
    connect(specialPlus, &QPushButton::clicked, this,
            [this]() { specialWindowSpin_->stepUp(); });

    speedCombo_ = new QComboBox(settingsCard);
    speedCombo_->addItem(QStringLiteral("慢"), slowIntervalMs);
    speedCombo_->addItem(QStringLiteral("中"), normalIntervalMs);
    speedCombo_->addItem(QStringLiteral("快"), fastIntervalMs);
    speedCombo_->setCurrentIndex(1);
    speedCombo_->setFixedHeight(36);
    speedCombo_->setMinimumWidth(88);
    speedCombo_->setToolTip(QStringLiteral("每个模拟分钟停留的时间；没有事件的长空档会自动快进。"));

    settingsLayout->addWidget(memberPageLabel(QStringLiteral("营业日"), "Muted"));
    settingsLayout->addWidget(dateEdit_);
    settingsLayout->addSpacing(24);
    settingsLayout->addWidget(memberPageLabel(QStringLiteral("一般窗口数"), "Muted"));
    settingsLayout->addWidget(generalCountGroup_);
    settingsLayout->addSpacing(24);
    settingsLayout->addWidget(memberPageLabel(QStringLiteral("特殊窗口数"), "Muted"));
    settingsLayout->addWidget(specialCountGroup_);
    settingsLayout->addSpacing(24);
    settingsLayout->addWidget(memberPageLabel(QStringLiteral("播放速度"), "Muted"));
    settingsLayout->addWidget(speedCombo_);
    settingsLayout->addStretch();

    // 当前时间卡片：左侧大号时钟，右侧显示本次模拟的状态说明。
    auto* clockCard = createCard(this);
    auto* clockLayout = new QHBoxLayout(clockCard);
    clockLayout->setContentsMargins(18, 12, 18, 12);
    clockLayout->setSpacing(16);

    auto* clockColumn = new QVBoxLayout;
    clockColumn->setSpacing(0);
    clockLabel_ = memberPageLabel(QStringLiteral("08:00"), "Clock");
    clockDetailLabel_ = memberPageLabel(QString(), "Muted");
    clockColumn->addWidget(clockLabel_);
    clockColumn->addWidget(clockDetailLabel_);
    clockLayout->addLayout(clockColumn);
    clockLayout->addStretch();

    statusLabel_ = memberPageLabel(QString(), "Muted");
    statusLabel_->setWordWrap(true);
    statusLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    statusLabel_->setMaximumWidth(640);
    clockLayout->addWidget(statusLabel_, 0, Qt::AlignRight | Qt::AlignVCenter);

    // 窗口状态卡片：表格按窗口数自动调整高度，未开始时显示空态提示。
    auto* windowCard = createCard(this);
    auto* windowLayout = new QVBoxLayout(windowCard);
    windowLayout->setContentsMargins(18, 14, 18, 16);
    windowLayout->setSpacing(10);
    windowLayout->addWidget(memberPageLabel(QStringLiteral("窗口状态"), "SectionTitle"));

    windowTable_ = new QTableWidget(0, 5, windowCard);
    windowTable_->setHorizontalHeaderLabels({QStringLiteral("窗口"), QStringLiteral("类型"),
                                             QStringLiteral("状态"), QStringLiteral("当前号码"),
                                             QStringLiteral("开始时间")});
    windowTable_->verticalHeader()->setVisible(false);
    windowTable_->verticalHeader()->setDefaultSectionSize(34);
    windowTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    windowTable_->setSelectionMode(QAbstractItemView::NoSelection);
    windowTable_->setFocusPolicy(Qt::NoFocus);
    windowTable_->setAlternatingRowColors(true);
    windowTable_->setShowGrid(false);
    windowTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    windowTable_->setFixedHeight(140);

    windowEmptyLabel_ = memberPageLabel(
        QStringLiteral("点击「开始模拟」后，这里会显示每个窗口的类型、状态、当前号码和开始时间。"),
        "EmptyHint");
    windowEmptyLabel_->setAlignment(Qt::AlignCenter);
    windowEmptyLabel_->setWordWrap(true);
    windowEmptyLabel_->setMinimumHeight(80);

    windowLayout->addWidget(windowTable_);
    windowLayout->addWidget(windowEmptyLabel_);

    queuePanel_ = new WaitingQueuePanel(this);

    // 底部操作条：左侧客户摘要，右侧保存与开始按钮。
    customerSummaryLabel_ = memberPageLabel(QString(), "Muted");

    startButton_ = new QPushButton(QStringLiteral("开始模拟"), this);
    startButton_->setObjectName(QStringLiteral("Primary"));
    startButton_->setMinimumSize(124, 40);
    startButton_->setCursor(Qt::PointingHandCursor);

    saveButton_ = new QPushButton(QStringLiteral("保存本次结果"), this);
    saveButton_->setMinimumSize(124, 40);
    saveButton_->setCursor(Qt::PointingHandCursor);
    saveButton_->setEnabled(false);

    auto* actionRow = new QHBoxLayout;
    actionRow->setSpacing(10);
    actionRow->addWidget(customerSummaryLabel_, 1);
    actionRow->addWidget(saveButton_);
    actionRow->addWidget(startButton_);

    // 页面内容放进滚动区：窗口较小时可以上下滚动，放大后卡片自然拉伸。
    auto* content = new QWidget;
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(24, 18, 24, 18);
    layout->setSpacing(14);
    layout->addLayout(titleRow);
    layout->addWidget(subtitleLabel_);
    layout->addWidget(settingsCard);
    layout->addWidget(clockCard);
    layout->addWidget(windowCard);
    layout->addWidget(queuePanel_, 1);
    layout->addLayout(actionRow);

    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("PageScroll"));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setWidget(content);

    auto* pageLayout = new QVBoxLayout(this);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->addWidget(scroll);

    timer_ = new QTimer(this);
    timer_->setInterval(speedCombo_->currentData().toInt());
    connect(timer_, &QTimer::timeout, this, &BankSimulationPage::tick);
    connect(startButton_, &QPushButton::clicked, this, [this]() { startSimulation(); });
    connect(saveButton_, &QPushButton::clicked, this, [this]() {
        if (hasResult_) {
            emit saveRequested();
        }
    });
    connect(generalWindowSpin_, &QSpinBox::valueChanged, this,
            [this](int) { refreshWindowChip(); });
    connect(specialWindowSpin_, &QSpinBox::valueChanged, this,
            [this](int) { refreshWindowChip(); });
    connect(speedCombo_, &QComboBox::currentIndexChanged, this, [this](int) {
        timer_->setInterval(speedCombo_->currentData().toInt());
    });
}

void BankSimulationPage::setCustomers(std::vector<Customer> customers) {
    // 只保存快照：模拟运行中客户列表变化不影响正在进行的这一次模拟。
    customers_ = std::move(customers);
    refreshCustomerSummary();
}

bool BankSimulationPage::startSimulation() {
    if (timer_->isActive()) {
        return false;
    }

    SimulationRequest request;
    request.businessDate = dateEdit_->date().toString(Qt::ISODate).toStdString();
    request.config.generalWindowCount = generalWindowSpin_->value();
    request.config.specialWindowCount = specialWindowSpin_->value();
    request.customers = customers_;

    std::string error;
    // 先校验再装载，避免输入不合法时把上一次已完成模拟的页面状态清空。
    if (!validateSimulationRequest(request, error) || !simulation_.prepare(request, error)) {
        QMessageBox::warning(this, QStringLiteral("无法开始模拟"),
                             QString::fromStdString(error));
        return false;
    }

    hasResult_ = false;
    result_ = SimulationResult{};
    displayMinute_ = 0;
    saveButton_->setEnabled(false);
    startButton_->setEnabled(false);
    applyLock(true);
    timer_->setInterval(speedCombo_->currentData().toInt());
    refreshClock();
    refreshWindowTable();
    refreshQueues();
    refreshRunningStatus();

    if (simulation_.finished()) {
        // 客户列表为空：按文档直接结束，两类都是 0 人，记录为空但仍可保存。
        finishSimulation();
        return true;
    }

    timer_->start();
    return true;
}

bool BankSimulationPage::isRunning() const {
    return timer_->isActive();
}

bool BankSimulationPage::hasResult() const {
    return hasResult_;
}

std::optional<int> BankSimulationPage::currentMinute() const {
    if (!simulation_.prepared()) {
        return std::nullopt;
    }
    return displayMinute_;
}

void BankSimulationPage::tick() {
    if (!simulation_.prepared() || simulation_.finished()) {
        finishSimulation();
        return;
    }

    const std::optional<int> nextMinute = simulation_.nextEventMinute();
    if (!nextMinute.has_value()) {
        finishSimulation();
        return;
    }

    if (displayMinute_ < *nextMinute) {
        // 这一段没有事件，只推进时钟；空档太长时直接快进，只保留最后几格逐分钟显示。
        const int gap = *nextMinute - displayMinute_;
        displayMinute_ += gap > maxAnimatedGapMinutes ? gap - maxAnimatedGapMinutes : 1;
        if (displayMinute_ < *nextMinute) {
            refreshClock();
            refreshRunningStatus();
            return;
        }
        // 时钟正好走到事件分钟：同一拍就把该分钟办结、到达与叫号处理掉，
        // 避免界面先显示 08:16 而窗口还停留在 08:15 的状态。
    }

    std::string error;
    if (!simulation_.step(error)) {
        if (!error.empty()) {
            abortSimulation(error);
            return;
        }
        finishSimulation();
        return;
    }

    displayMinute_ = simulation_.currentMinute();
    refreshClock();
    refreshWindowTable();
    refreshQueues();
    refreshRunningStatus();

    if (simulation_.finished()) {
        finishSimulation();
    }
}

void BankSimulationPage::finishSimulation() {
    if (timer_->isActive()) {
        timer_->stop();
    }

    result_ = simulation_.result();
    hasResult_ = true;
    displayMinute_ = simulation_.currentMinute();
    saveButton_->setEnabled(true);
    startButton_->setEnabled(true);
    applyLock(false);

    refreshClock();
    refreshWindowTable();
    refreshQueues();

    int generalCount = 0;
    int specialCount = 0;
    for (const ServiceRecord& record : result_.records) {
        if (record.serviceType == ServiceType::Special) {
            ++specialCount;
        } else {
            ++generalCount;
        }
    }

    statusLabel_->setText(
        QStringLiteral("模拟结束：营业日 %1，共办理 %2 人（一般 %3、特殊 %4）。"
                       "点击「保存本次结果」写入记录与统计。")
            .arg(QString::fromStdString(result_.businessDate))
            .arg(static_cast<int>(result_.records.size()))
            .arg(generalCount)
            .arg(specialCount));
    emit simulationFinished();
}

void BankSimulationPage::abortSimulation(const std::string& error) {
    // 先停掉定时器再弹模态框，避免弹窗事件循环期间反复触发 tick() 重入。
    if (timer_->isActive()) {
        timer_->stop();
    }

    hasResult_ = false;
    result_ = SimulationResult{};
    saveButton_->setEnabled(false);
    startButton_->setEnabled(true);
    applyLock(false);

    refreshClock();
    refreshWindowTable();
    refreshQueues();

    const QString reason = QString::fromStdString(error);
    statusLabel_->setText(
        QStringLiteral("模拟中断：%1（结果未完成，不可保存）").arg(reason));
    QMessageBox::warning(this, QStringLiteral("模拟中断"), reason);
}

void BankSimulationPage::applyLock(bool locked) {
    // 模拟运行中锁定日期与窗口数，结束后才允许修改并重新模拟。
    dateEdit_->setEnabled(!locked);
    generalCountGroup_->setEnabled(!locked);
    specialCountGroup_->setEnabled(!locked);
}

void BankSimulationPage::refreshClock() {
    const int minute = currentMinute().value_or(0);
    clockLabel_->setText(formatMinute(minute));

    QString detail = QStringLiteral("开门第 %1 分钟").arg(minute);
    if (minute >= SimulationConfig::businessMinutes) {
        detail += QStringLiteral(" · 已关门，继续办理剩余客户");
    }
    clockDetailLabel_->setText(detail);
}

void BankSimulationPage::refreshWindowTable() {
    const std::vector<Window>& windows = simulation_.windows();
    const bool hasWindows = !windows.empty();
    windowTable_->setVisible(hasWindows);
    windowEmptyLabel_->setVisible(!hasWindows);
    windowTable_->setRowCount(static_cast<int>(windows.size()));

    for (int row = 0; row < static_cast<int>(windows.size()); ++row) {
        const Window& window = windows[static_cast<std::size_t>(row)];
        const bool busy = window.isBusy() && window.currentCustomer.has_value();

        QString ticketText = QStringLiteral("-");
        QString startText = QStringLiteral("-");
        if (busy) {
            ticketText = formatTicket(window.currentCustomer->ticketNumber);
            const std::optional<int> startMinute = simulation_.windowStartMinute(window.number);
            if (startMinute.has_value()) {
                startText = formatMinute(*startMinute);
            }
        }

        const QStringList cells = {
            QString::number(window.number),
            window.type == WindowType::Special ? QStringLiteral("特殊") : QStringLiteral("一般"),
            busy ? QStringLiteral("办理中") : QStringLiteral("空闲"),
            ticketText,
            startText,
        };
        for (int column = 0; column < cells.size(); ++column) {
            auto* item = new QTableWidgetItem(cells.at(column));
            item->setTextAlignment(Qt::AlignCenter);
            if (column == 2) {
                // 办理中的窗口用主色加粗，空闲窗口用灰字，方便一眼看出运行状态。
                if (busy) {
                    item->setForeground(QColor(QStringLiteral("#2259af")));
                    QFont font = item->font();
                    font.setBold(true);
                    item->setFont(font);
                } else {
                    item->setForeground(QColor(QStringLiteral("#64738a")));
                }
            }
            windowTable_->setItem(row, column, item);
        }
    }

    if (hasWindows) {
        // 表格只占内容需要的高度，把多余空间留给下方的等候队列。
        const int headerHeight = qMax(32, windowTable_->horizontalHeader()->sizeHint().height());
        const int rowHeight = windowTable_->verticalHeader()->defaultSectionSize();
        const int desired = headerHeight + windowTable_->rowCount() * rowHeight + 6;
        windowTable_->setFixedHeight(qBound(140, desired, 320));
    }
}

void BankSimulationPage::refreshQueues() {
    if (!simulation_.prepared()) {
        queuePanel_->clearQueues();
        return;
    }
    queuePanel_->setQueues(simulation_.waitingQueue().generalCustomers(),
                           simulation_.waitingQueue().specialCustomers());
}

void BankSimulationPage::refreshCustomerSummary() {
    int generalCount = 0;
    int specialCount = 0;
    for (const Customer& customer : customers_) {
        if (customer.serviceType == ServiceType::Special) {
            ++specialCount;
        } else {
            ++generalCount;
        }
    }

    customerChip_->setText(
        QStringLiteral("客户 %1 人").arg(static_cast<int>(customers_.size())));

    if (customers_.empty()) {
        customerSummaryLabel_->setText(
            QStringLiteral("客户列表为空：启动后直接结束，两类均为 0 人、平均逗留显示 —。"));
        return;
    }
    customerSummaryLabel_->setText(QStringLiteral("客户列表：共 %1 人（一般 %2、特殊 %3）")
                                       .arg(static_cast<int>(customers_.size()))
                                       .arg(generalCount)
                                       .arg(specialCount));
}

void BankSimulationPage::refreshWindowChip() {
    windowChip_->setText(QStringLiteral("窗口 %1 一般 + %2 特殊")
                             .arg(generalWindowSpin_->value())
                             .arg(specialWindowSpin_->value()));
}

void BankSimulationPage::refreshRunningStatus() {
    int busyWindows = 0;
    for (const Window& window : simulation_.windows()) {
        if (window.isBusy()) {
            ++busyWindows;
        }
    }
    const int generalWaiting =
        static_cast<int>(simulation_.waitingQueue().generalCustomers().size());
    const int specialWaiting =
        static_cast<int>(simulation_.waitingQueue().specialCustomers().size());

    statusLabel_->setText(
        QStringLiteral("模拟进行中：第 %1 分钟 · 一般队列 %2 人、特殊队列 %3 人 · 忙碌窗口 %4/%5")
            .arg(displayMinute_)
            .arg(generalWaiting)
            .arg(specialWaiting)
            .arg(busyWindows)
            .arg(static_cast<int>(simulation_.windows().size())));
}

} // namespace a3
