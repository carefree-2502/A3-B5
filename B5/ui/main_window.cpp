// 独立版从这里发起搜索、接收取消和显示结果。后台持有输入副本，界面只在主线程更新。

#include "main_window.hpp"

#include "cost_input_page.hpp"
#include "page_style.hpp"
#include "performance_page.hpp"
#include "result_page.hpp"
#include "search_panel.hpp"
#include "solver/assignment_solver.hpp"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMetaObject>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QString>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QVariant>

#include <optional>
#include <utility>
#include <vector>

namespace b5 {
namespace {

// 主窗口额外外观：背景、策略下拉框与页签。页面自身的样式由 page_style 统一提供。
const char* const kWindowExtraStyle = R"(
    QWidget#b5Central { background-color: #edf3ef; }
    QComboBox { background-color: #ffffff; border: 1px solid #cbdcd2; border-radius: 7px;
        color: #142d24; min-height: 28px; padding: 3px 10px; }
    QComboBox:focus { border-color: #408d74; }
    QTabWidget::pane { border: 0; background: transparent; }
    QTabBar::tab { background-color: #e3ece7; color: #375348; border: 0; border-radius: 7px;
        padding: 6px 16px; margin-right: 6px; font-weight: 600; }
    QTabBar::tab:selected { background-color: #21634c; color: #ffffff; }
    QSplitter::handle { background: transparent; width: 10px; }
    QLabel#solveStatus { color: #375348; }
)";

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setupUi();
}

MainWindow::~MainWindow() {
    // 窗口关闭或析构时先请求取消，再等待后台线程结束，避免访问已销毁的对象。
    cancelRequested_.store(true);
    if (performancePage_ != nullptr) {
        performancePage_->requestCancel();
    }
    if (worker_.joinable()) {
        worker_.join();
    }
}

void MainWindow::setupUi() {
    setObjectName(QStringLiteral("b5MainWindow"));
    setWindowTitle(tr("B5 最佳任务分配方案"));
    resize(1180, 760);
    page_style::apply(*this);
    setStyleSheet(styleSheet() + QString::fromUtf8(kWindowExtraStyle));

    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("b5Central"));
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);

    // 顶部工具条：选择搜索策略，触发求解或取消。
    auto* toolbar = new QFrame(central);
    toolbar->setProperty("role", "panel");
    auto* toolbarLayout = new QHBoxLayout(toolbar);
    toolbarLayout->setContentsMargins(14, 9, 14, 9);
    toolbarLayout->setSpacing(10);

    auto* modeLabel = new QLabel(tr("搜索策略"), toolbar);
    modeLabel->setProperty("role", "sectionTitle");
    modeCombo_ = new QComboBox(toolbar);
    modeCombo_->setObjectName(QStringLiteral("solveMode"));
    modeCombo_->setAccessibleName(tr("搜索策略"));
    const std::vector<SolveMode> modes = {
        SolveMode::NaiveDfs, SolveMode::CostPrunedDfs,
        SolveMode::BranchAndBoundDfs, SolveMode::BestFirstAStar,
    };
    for (const SolveMode mode : modes) {
        modeCombo_->addItem(QString::fromUtf8(solveModeName(mode)), static_cast<int>(mode));
    }
    modeCombo_->setCurrentIndex(2); // 默认 DFS 分支限界
    modeCombo_->setMinimumWidth(300);

    solveButton_ = new QPushButton(tr("求解"), toolbar);
    solveButton_->setObjectName(QStringLiteral("solveButton"));
    solveButton_->setProperty("role", "primary");
    cancelButton_ = new QPushButton(tr("取消"), toolbar);
    cancelButton_->setObjectName(QStringLiteral("cancelButton"));

    toolbarLayout->addWidget(modeLabel);
    toolbarLayout->addWidget(modeCombo_);
    toolbarLayout->addStretch(1);
    toolbarLayout->addWidget(cancelButton_);
    toolbarLayout->addWidget(solveButton_);
    layout->addWidget(toolbar);

    inputPage_ = new CostInputPage(central);
    resultPage_ = new ResultPage(central);

    auto* solveSplitter = new QSplitter(Qt::Horizontal, central);
    solveSplitter->setObjectName(QStringLiteral("solveSplitter"));
    solveSplitter->addWidget(inputPage_);
    solveSplitter->addWidget(resultPage_);
    solveSplitter->setStretchFactor(0, 1);
    solveSplitter->setStretchFactor(1, 1);

    // 搜索过程页：默认接入成员 2 的 SearchPanel；setSearchPanel(nullptr) 时显示占位提示。
    searchPlaceholder_ = new QLabel(
        tr("搜索面板未接入。\n可通过 setSearchPanel() 接入成员 2 的搜索面板。"),
        central);
    searchPlaceholder_->setObjectName(QStringLiteral("searchPlaceholder"));
    searchPlaceholder_->setAlignment(Qt::AlignCenter);
    searchPlaceholder_->setWordWrap(true);

    searchStack_ = new QStackedWidget(central);
    searchStack_->setObjectName(QStringLiteral("searchPanelHost"));
    searchStack_->addWidget(searchPlaceholder_);
    setSearchPanel(new SearchPanel(central));

    performancePage_ = new PerformancePage(central);

    auto* tabs = new QTabWidget(central);
    tabs->setObjectName(QStringLiteral("mainTabs"));
    tabs->addTab(solveSplitter, tr("矩阵与结果"));
    tabs->addTab(searchStack_, tr("搜索过程"));
    tabs->addTab(performancePage_, tr("性能对比"));
    layout->addWidget(tabs, 1);

    statusLabel_ = new QLabel(
        tr("就绪：在左侧填写或导入费用矩阵，选择策略后点击「求解」。"), central);
    statusLabel_->setObjectName(QStringLiteral("solveStatus"));
    statusLabel_->setWordWrap(true);
    layout->addWidget(statusLabel_);

    setCentralWidget(central);

    connect(solveButton_, &QPushButton::clicked, this, &MainWindow::startSolve);
    connect(cancelButton_, &QPushButton::clicked, this, &MainWindow::requestCancel);
    connect(inputPage_, &CostInputPage::matrixChanged, this, &MainWindow::onMatrixChanged);
    connect(performancePage_, &PerformancePage::comparisonRequested, this,
            &MainWindow::startComparison);
    connect(performancePage_, &PerformancePage::runningChanged, this,
            [this](bool) { updateControls(); });

    updateControls();
}

SolveMode MainWindow::currentMode() const {
    return static_cast<SolveMode>(modeCombo_->currentData().toInt());
}

void MainWindow::setSearchPanel(QWidget* panel) {
    if (searchPanel_ == panel) {
        return;
    }
    if (searchPanelImpl_ != nullptr) {
        disconnect(searchPanelImpl_, &SearchPanel::cancelRequested,
                   this, &MainWindow::requestCancel);
        searchPanelImpl_ = nullptr;
    }
    if (searchPanel_ != nullptr) {
        searchStack_->removeWidget(searchPanel_);
        searchPanel_->deleteLater();
    }
    searchPanel_ = panel;
    if (searchPanel_ == nullptr) {
        searchStack_->setCurrentWidget(searchPlaceholder_);
        return;
    }
    searchStack_->addWidget(searchPanel_);
    searchStack_->setCurrentWidget(searchPanel_);
    searchPanelImpl_ = qobject_cast<SearchPanel*>(searchPanel_);
    if (searchPanelImpl_ != nullptr) {
        connect(searchPanelImpl_, &SearchPanel::cancelRequested, this, &MainWindow::requestCancel);
    }
}

// 按钮触发时固定矩阵和策略。开新线程前处理上一轮线程的生命周期，防止销毁仍可连接的线程。
void MainWindow::startSolve() {
    if (solving_.load()) {
        return;
    }
    if (performancePage_ != nullptr && performancePage_->isRunning()) {
        statusLabel_->setText(tr("性能对比进行中，请等待完成或取消后再求解。"));
        return;
    }

    // 取一次矩阵快照：之后即使界面被改动，本次求解也只读这份快照。
    QString error;
    const std::optional<CostMatrix> snapshot = inputPage_->matrixSnapshot(error);
    if (!snapshot.has_value()) {
        resultPage_->setError(error);
        statusLabel_->setText(tr("无法开始求解：%1").arg(error));
        return;
    }

    if (worker_.joinable()) {
        worker_.join();
    }

    snapshot_ = *snapshot;
    activeMode_ = currentMode();
    cancelRequested_.store(false);
    solving_.store(true);
    updateControls();
    resultPage_->clear();
    if (searchPanelImpl_ != nullptr) {
        searchPanelImpl_->reset();
        searchPanelImpl_->setMode(activeMode_);
        searchPanelImpl_->setRunning(true);
    }
    statusLabel_->setText(tr("求解中（%1）…").arg(QString::fromUtf8(solveModeName(activeMode_))));
    emit solveStarted(activeMode_);

    const CostMatrix workerSnapshot = snapshot_;
    const SolveMode mode = activeMode_;
    worker_ = std::thread([this, workerSnapshot, mode]() {
        // 成员 2 的受控入口：按节点响应取消，并缓存事件供 SearchPanel 回放。
        SolveOptions options;
        options.recordEvents = true;
        options.maxEvents = 1024;
        options.shouldCancel = [this]() { return cancelRequested_.load(); };
        const AssignmentResult result = solveAssignment(workerSnapshot, mode, options);
        QMetaObject::invokeMethod(
            this,
            [this, result, mode]() { finishSolve(result, mode); },
            Qt::QueuedConnection);
    });
}

void MainWindow::startComparison() {
    if (solving_.load() || performancePage_ == nullptr || performancePage_->isRunning()) {
        return;
    }
    // 性能对比同样只使用矩阵快照；取得快照失败时在性能对比页给出原因。
    QString error;
    const std::optional<CostMatrix> snapshot = inputPage_->matrixSnapshot(error);
    if (!snapshot.has_value()) {
        performancePage_->setStatusMessage(tr("无法开始性能对比：%1").arg(error));
        return;
    }
    performancePage_->startComparison(*snapshot);
}

// 等待后台主动停下。收到取消请求到真正退出之间，用户仍不能再次启动同一任务。
void MainWindow::requestCancel() {
    if (!solving_.load()) {
        return;
    }
    if (!cancelRequested_.exchange(true)) {
        cancelButton_->setEnabled(false);
        statusLabel_->setText(tr("已请求取消，等待当前求解返回…"));
    }
}

// 输入一变，原来的总价、分配和回放对应旧矩阵，必须一起失效。
void MainWindow::onMatrixChanged() {
    if (solving_.load() || (performancePage_ != nullptr && performancePage_->isRunning())) {
        return;
    }
    // 矩阵被编辑后旧结果不再对应当前输入，同步清除结果页、搜索面板与性能对比页。
    resultPage_->clear();
    if (searchPanelImpl_ != nullptr) {
        searchPanelImpl_->reset();
    }
    if (performancePage_ != nullptr) {
        performancePage_->clearResults();
    }
    statusLabel_->setText(tr("费用矩阵已修改，请重新求解。"));
}

void MainWindow::updateControls() {
    const bool solving = solving_.load();
    const bool benchmarking = performancePage_ != nullptr && performancePage_->isRunning();
    const bool busy = solving || benchmarking;
    inputPage_->setEditingLocked(busy);
    modeCombo_->setEnabled(!busy);
    solveButton_->setEnabled(!busy);
    cancelButton_->setEnabled(solving);
    if (performancePage_ != nullptr) {
        performancePage_->setStartEnabled(!solving);
    }
}

// 后台结束再恢复编辑。取消、出错和正常结束要走不同的显示分支，不能只看有没有找到过叶子。
void MainWindow::finishSolve(const AssignmentResult& result, SolveMode mode) {
    if (worker_.joinable()) {
        worker_.join();
    }
    solving_.store(false);
    cancelRequested_.store(false);

    AssignmentResult shownResult = result;
    if (shownResult.status == SolveStatus::Completed && !shownResult.feasible) {
        shownResult.status = SolveStatus::InvalidInput;
    }
    const SolveStatus status = shownResult.status;
    switch (status) {
        case SolveStatus::Completed:
            resultPage_->setCompletedResult(snapshot_, shownResult);
            statusLabel_->setText(tr("求解完成（%1）：最小总费用 %2。")
                                      .arg(QString::fromUtf8(solveModeName(mode)))
                                      .arg(shownResult.minCost));
            break;
        case SolveStatus::Cancelled:
            resultPage_->setCancelled();
            statusLabel_->setText(tr("求解已取消。"));
            break;
        case SolveStatus::InvalidInput:
        case SolveStatus::NotRun:
        default:
            resultPage_->setError(tr("求解失败：费用矩阵无效或不存在可行方案。"));
            statusLabel_->setText(tr("求解失败。"));
            break;
    }

    if (searchPanelImpl_ != nullptr) {
        searchPanelImpl_->setRunning(false);
        searchPanelImpl_->setStatistics(shownResult);
        if (!shownResult.events.empty()) {
            searchPanelImpl_->setEvents(shownResult.events, shownResult.eventsTruncated);
        }
    }

    updateControls();
    emit solveFinished(status);
}

} // namespace b5
