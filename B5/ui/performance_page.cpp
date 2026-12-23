// 在这里选择重复次数和超时上限。留意每一种策略完成后怎样增加一行，以及中途取消时哪些数据有效。

#include "performance_page.hpp"

#include "page_style.hpp"
#include "solver/assignment_solver.hpp"

#include <QAbstractItemView>
#include <QColor>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMetaObject>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <utility>
#include <vector>

namespace b5 {
namespace {

constexpr int kRowCount = 4;
constexpr int kColumnCount = 8;

constexpr int kStatusColumn = 1;
constexpr int kCostColumn = 2;
constexpr int kExpandedColumn = 3;
constexpr int kPrunedColumn = 4;
constexpr int kGeneratedColumn = 5;
constexpr int kMedianColumn = 6;
constexpr int kValidationColumn = 7;

QString statusText(PerformanceStatus status) {
    switch (status) {
        case PerformanceStatus::Completed:
            return QStringLiteral("完成");
        case PerformanceStatus::TimedOut:
            return QStringLiteral("超时");
        case PerformanceStatus::Cancelled:
            return QStringLiteral("已取消");
        case PerformanceStatus::Failed:
            return QStringLiteral("失败");
    }
    return QStringLiteral("未知");
}

QColor statusColor(PerformanceStatus status) {
    switch (status) {
        case PerformanceStatus::Completed:
            return QColor(QStringLiteral("#21634c"));
        case PerformanceStatus::TimedOut:
            return QColor(QStringLiteral("#9c510e"));
        case PerformanceStatus::Cancelled:
            return QColor(QStringLiteral("#65756d"));
        case PerformanceStatus::Failed:
            return QColor(QStringLiteral("#a33a2a"));
    }
    return QColor(QStringLiteral("#264037"));
}

} // namespace

PerformancePage::PerformancePage(QWidget* parent) : QWidget(parent) {
    setupUi();
}

PerformancePage::~PerformancePage() {
    // 页面销毁前请求取消并等待后台对比线程结束，避免访问已销毁的对象。
    cancelRequested_.store(true);
    if (worker_.joinable()) {
        worker_.join();
    }
}

void PerformancePage::setupUi() {
    setObjectName(QStringLiteral("b5PerformancePage"));
    page_style::apply(*this);
    setStyleSheet(styleSheet() + QStringLiteral(R"(
        QWidget#b5PerformancePage { background-color: #edf3ef; }
    )"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 20);
    layout->setSpacing(10);

    auto* title = new QLabel(tr("性能对比"));
    title->setProperty("role", "pageTitle");
    layout->addWidget(title);

    auto* description = new QLabel(tr(
        "对当前费用矩阵快照依次运行四种策略：关闭过程展示，只统计求解调用本身的耗时，"
        "每个策略重复多次后取中位数。超时、取消单独标记；完成的结果会按矩阵独立校验"
        "方案合法性，并列最优方案也会分别校验。"));
    description->setProperty("role", "secondary");
    description->setWordWrap(true);
    layout->addWidget(description);

    auto* controlPanel = new QFrame(this);
    controlPanel->setProperty("role", "panel");
    auto* controlLayout = new QHBoxLayout(controlPanel);
    controlLayout->setContentsMargins(14, 9, 14, 9);
    controlLayout->setSpacing(10);

    controlLayout->addWidget(new QLabel(tr("重复次数"), controlPanel));
    repetitionsSpin_ = new QSpinBox(controlPanel);
    repetitionsSpin_->setObjectName(QStringLiteral("benchmarkRepetitions"));
    repetitionsSpin_->setRange(1, 20);
    repetitionsSpin_->setValue(5);
    repetitionsSpin_->setToolTip(tr("每个策略重复计时的次数，结果取中位数。"));
    controlLayout->addWidget(repetitionsSpin_);

    controlLayout->addSpacing(16);
    controlLayout->addWidget(new QLabel(tr("单次超时 (ms)"), controlPanel));
    timeoutSpin_ = new QSpinBox(controlPanel);
    timeoutSpin_->setObjectName(QStringLiteral("benchmarkTimeout"));
    timeoutSpin_->setRange(100, 600000);
    timeoutSpin_->setSingleStep(1000);
    timeoutSpin_->setValue(30000);
    timeoutSpin_->setToolTip(tr(
        "单次求解超过该时限时将尽快中断并记为超时。"));
    controlLayout->addWidget(timeoutSpin_);

    controlLayout->addStretch(1);
    cancelButton_ = new QPushButton(tr("取消"), controlPanel);
    cancelButton_->setObjectName(QStringLiteral("cancelBenchmark"));
    startButton_ = new QPushButton(tr("开始对比"), controlPanel);
    startButton_->setObjectName(QStringLiteral("startBenchmark"));
    startButton_->setProperty("role", "primary");
    controlLayout->addWidget(cancelButton_);
    controlLayout->addWidget(startButton_);
    layout->addWidget(controlPanel);

    summaryLabel_ = new QLabel(this);
    summaryLabel_->setObjectName(QStringLiteral("benchmarkSummary"));
    summaryLabel_->setWordWrap(true);
    layout->addWidget(summaryLabel_);

    table_ = new QTableWidget(kRowCount, kColumnCount, this);
    table_->setObjectName(QStringLiteral("benchmarkTable"));
    table_->setHorizontalHeaderLabels(
        {tr("策略"), tr("状态"), tr("最优费用"), tr("展开节点"), tr("剪枝分支"),
         tr("生成节点"), tr("中位数耗时 (ms)"), tr("方案校验")});
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setDefaultSectionSize(32);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setFocusPolicy(Qt::NoFocus);
    table_->setAlternatingRowColors(true);
    table_->setShowGrid(false);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(table_, 1);

    statusLabel_ = new QLabel(tr("就绪：点击「开始对比」运行四种策略。"), this);
    statusLabel_->setObjectName(QStringLiteral("benchmarkStatus"));
    statusLabel_->setWordWrap(true);
    layout->addWidget(statusLabel_);

    connect(startButton_, &QPushButton::clicked, this, [this]() {
        if (!running_.load()) {
            emit comparisonRequested();
        }
    });
    connect(cancelButton_, &QPushButton::clicked, this, &PerformancePage::requestCancel);

    resetTable();
    updateControls();
}

void PerformancePage::resetTable() {
    const std::vector<SolveMode> modes = {SolveMode::NaiveDfs, SolveMode::CostPrunedDfs,
                                          SolveMode::BranchAndBoundDfs,
                                          SolveMode::BestFirstAStar};
    table_->setRowCount(kRowCount);
    for (int row = 0; row < kRowCount; ++row) {
        const QString modeName =
            QString::fromUtf8(solveModeName(modes[static_cast<std::size_t>(row)]));
        for (int column = 0; column < kColumnCount; ++column) {
            const QString text = column == 0 ? modeName : QStringLiteral("—");
            auto* item = new QTableWidgetItem(text);
            item->setTextAlignment(column == 0 ? (Qt::AlignLeft | Qt::AlignVCenter)
                                               : Qt::AlignCenter);
            table_->setItem(row, column, item);
        }
    }
}

void PerformancePage::setStatusMessage(const QString& text) {
    statusLabel_->setText(text);
}

void PerformancePage::clearResults() {
    if (running_.load()) {
        return;
    }
    report_ = PerformanceReport{};
    resetTable();
    summaryLabel_->clear();
    statusLabel_->setText(tr("费用矩阵已修改，请重新开始性能对比。"));
}

void PerformancePage::setStartEnabled(bool enabled) {
    startEnabled_ = enabled;
    updateControls();
}

bool PerformancePage::startComparison(const CostMatrix& snapshot) {
    if (running_.load()) {
        return false;
    }
    if (snapshot.empty() || snapshot.rows() < snapshot.cols()) {
        setStatusMessage(tr("费用矩阵尚未填写完整，无法开始性能对比。"));
        return false;
    }
    if (worker_.joinable()) {
        worker_.join();
    }

    PerformanceOptions options;
    options.repetitions = repetitionsSpin_->value();
    options.timeoutMilliseconds = static_cast<double>(timeoutSpin_->value());

    report_ = PerformanceReport{};
    cancelRequested_.store(false);
    running_.store(true);
    resetTable();
    summaryLabel_->clear();
    statusLabel_->setText(tr("正在对比：关闭过程展示，依次运行四种策略…"));
    updateControls();
    emit runningChanged(true);

    worker_ = std::thread([this, snapshot, options]() {
        const PerformanceReport report = runPerformanceComparison(
            snapshot, options, [this]() { return cancelRequested_.load(); },
            [this](const PerformanceRow& row) {
                // 行结果来自后台线程，排队回界面线程刷新对应行。
                QMetaObject::invokeMethod(
                    this, [this, row]() { showRow(row); }, Qt::QueuedConnection);
            });
        QMetaObject::invokeMethod(
            this, [this, report]() { finishComparison(report); }, Qt::QueuedConnection);
    });
    return true;
}

void PerformancePage::requestCancel() {
    if (!running_.load()) {
        return;
    }
    if (!cancelRequested_.exchange(true)) {
        cancelButton_->setEnabled(false);
        statusLabel_->setText(tr("已请求取消，正在中止当前策略…"));
    }
}

void PerformancePage::updateControls() {
    const bool running = running_.load();
    repetitionsSpin_->setEnabled(!running);
    timeoutSpin_->setEnabled(!running);
    startButton_->setEnabled(!running && startEnabled_);
    cancelButton_->setEnabled(running);
}

// 一行对应一种策略，先区分正常结束、超时、取消，再决定哪些数值有比较意义。
void PerformancePage::showRow(const PerformanceRow& row) {
    const int tableRow = static_cast<int>(row.mode);
    if (tableRow < 0 || tableRow >= table_->rowCount()) {
        return;
    }
    auto setCell = [this, tableRow](int column, const QString& text, bool center) {
        auto* item = table_->item(tableRow, column);
        if (item == nullptr) {
            item = new QTableWidgetItem;
            table_->setItem(tableRow, column, item);
        }
        item->setText(text);
        item->setTextAlignment(center ? Qt::AlignCenter : (Qt::AlignLeft | Qt::AlignVCenter));
    };

    const bool feasible = row.result.feasible;
    const QString dash = QStringLiteral("—");

    QString status = statusText(row.status);
    if (!row.message.empty()) {
        status += QStringLiteral("（%1）").arg(QString::fromStdString(row.message));
    }
    setCell(0, QString::fromUtf8(solveModeName(row.mode)), false);
    setCell(kStatusColumn, status, true);
    setCell(kCostColumn, feasible ? QString::number(row.result.minCost) : dash, true);
    setCell(kExpandedColumn,
            feasible ? QString::number(static_cast<qulonglong>(row.result.expandedNodes)) : dash,
            true);
    setCell(kPrunedColumn,
            feasible ? QString::number(static_cast<qulonglong>(row.result.prunedBranches)) : dash,
            true);
    setCell(kGeneratedColumn,
            feasible ? QString::number(static_cast<qulonglong>(row.result.generatedNodes)) : dash,
            true);
    setCell(kMedianColumn,
            row.completedRuns > 0 ? QString::number(row.medianMilliseconds, 'f', 3) : dash, true);

    QString validation = dash;
    if (feasible) {
        if (row.planValid) {
            validation = QStringLiteral("合法");
        } else if (!row.planMessage.empty()) {
            validation = QStringLiteral("不合法：%1").arg(QString::fromStdString(row.planMessage));
        } else {
            validation = QStringLiteral("不合法");
        }
    }
    setCell(kValidationColumn, validation, false);

    if (auto* statusItem = table_->item(tableRow, kStatusColumn)) {
        statusItem->setForeground(statusColor(row.status));
    }
    if (auto* validationItem = table_->item(tableRow, kValidationColumn)) {
        validationItem->setForeground(
            feasible && row.planValid ? statusColor(PerformanceStatus::Completed)
                                      : statusColor(PerformanceStatus::Failed));
    }
}

// 完整汇总到这里才能比较各个策略的结果。耗时排序不能说明方案的费用是否正确。
void PerformancePage::finishComparison(const PerformanceReport& report) {
    if (worker_.joinable()) {
        worker_.join();
    }
    report_ = report;
    for (const PerformanceRow& row : report.rows) {
        showRow(row);
    }

    running_.store(false);
    cancelRequested_.store(false);

    int completed = 0;
    int timedOut = 0;
    int cancelled = 0;
    int failed = 0;
    for (const PerformanceRow& row : report.rows) {
        switch (row.status) {
            case PerformanceStatus::Completed:
                ++completed;
                break;
            case PerformanceStatus::TimedOut:
                ++timedOut;
                break;
            case PerformanceStatus::Cancelled:
                ++cancelled;
                break;
            case PerformanceStatus::Failed:
                ++failed;
                break;
        }
    }

    QString summary;
    if (completed == 0) {
        summary = tr("没有完成的策略。");
    } else {
        summary = tr("完成 %1/4 个策略").arg(completed);
        if (report.costsAgree) {
            summary += tr("；最优费用一致：%1").arg(report.commonMinCost);
        } else {
            summary += tr("；注意：各策略的最优费用不一致");
        }
        summary += report.allPlansValid ? tr("；方案校验全部合法") : tr("；存在不合法的方案");
        if (report.hasTiedOptimalPlans) {
            summary += tr("；发现并列最优方案（方案不同、费用相同），已分别校验");
        }
        summary += tr("。");
    }
    summaryLabel_->setText(summary);
    statusLabel_->setText(tr("对比结束：完成 %1、超时 %2、取消 %3、失败 %4。")
                              .arg(completed)
                              .arg(timedOut)
                              .arg(cancelled)
                              .arg(failed));

    updateControls();
    emit runningChanged(false);
    emit comparisonFinished(report_);
}

} // namespace b5
