// 这个面板消费已经记录的搜索动作。往前播放一个动作，后退则按较短的前缀重建状态。

#include "search_panel.hpp"

#include "page_style.hpp"
#include "solver/assignment_solver.hpp"

#include <QAbstractItemView>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace b5 {

namespace {

// 费用指标：上方说明文字，下方数值（右对齐，适配汇总区）。
QWidget* makeCostMetric(const QString& caption, const char* name, QLabel*& valueLabel) {
    auto* box = new QWidget;
    auto* boxLayout = new QVBoxLayout(box);
    boxLayout->setContentsMargins(0, 0, 0, 0);
    boxLayout->setSpacing(1);
    auto* captionLabel = new QLabel(caption);
    captionLabel->setProperty("role", "secondary");
    captionLabel->setAlignment(Qt::AlignRight);
    boxLayout->addWidget(captionLabel);
    valueLabel = new QLabel(QStringLiteral("—"));
    valueLabel->setObjectName(QString::fromLatin1(name));
    valueLabel->setAccessibleName(caption);
    valueLabel->setAlignment(Qt::AlignRight);
    valueLabel->setProperty("role", "count");
    boxLayout->addWidget(valueLabel);
    return box;
}

// 统计指标：上方说明文字，下方居中计数值。
QWidget* makeStatMetric(const QString& caption, const char* name, QLabel*& valueLabel) {
    auto* box = new QWidget;
    auto* boxLayout = new QVBoxLayout(box);
    boxLayout->setContentsMargins(0, 0, 0, 0);
    boxLayout->setSpacing(1);
    auto* captionLabel = new QLabel(caption);
    captionLabel->setProperty("role", "secondary");
    boxLayout->addWidget(captionLabel);
    valueLabel = new QLabel(QStringLiteral("0"));
    valueLabel->setObjectName(QString::fromLatin1(name));
    valueLabel->setAccessibleName(caption);
    valueLabel->setAlignment(Qt::AlignCenter);
    valueLabel->setProperty("role", "count");
    boxLayout->addWidget(valueLabel);
    return box;
}

} // namespace

SearchPanel::SearchPanel(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("b5SearchPanel"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 20);
    layout->setSpacing(10);

    auto* titleRow = new QHBoxLayout;
    auto* title = new QLabel(tr("搜索过程"));
    title->setProperty("role", "pageTitle");
    titleRow->addWidget(title);
    titleRow->addStretch(1);
    modeLabel_ = new QLabel;
    modeLabel_->setProperty("role", "count");
    titleRow->addWidget(modeLabel_);
    layout->addLayout(titleRow);

    // 状态与费用汇总
    auto* summary = new QFrame;
    summary->setProperty("role", "panel");
    auto* summaryLayout = new QHBoxLayout(summary);
    summaryLayout->setContentsMargins(15, 10, 15, 10);
    summaryLayout->setSpacing(18);
    status_ = new QLabel(tr("等待求解。"));
    status_->setObjectName(QStringLiteral("searchStatus"));
    status_->setAccessibleName(tr("搜索状态"));
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    summaryLayout->addWidget(status_, 1);
    summaryLayout->addWidget(makeCostMetric(tr("当前费用"), "currentCost", currentCostLabel_));
    summaryLayout->addWidget(makeCostMetric(tr("当前最优"), "bestCost", bestCostLabel_));
    layout->addWidget(summary);

    // 节点统计
    auto* stats = new QFrame;
    stats->setProperty("role", "panel");
    auto* statsLayout = new QVBoxLayout(stats);
    statsLayout->setContentsMargins(15, 10, 15, 12);
    statsLayout->setSpacing(7);
    auto* statsTitle = new QLabel(tr("搜索统计"));
    statsTitle->setProperty("role", "sectionTitle");
    statsLayout->addWidget(statsTitle);
    auto* statsRow = new QHBoxLayout;
    statsRow->setSpacing(16);
    statsRow->addWidget(makeStatMetric(tr("已访问节点"), "visitedNodes", visitedNodesLabel_));
    statsRow->addWidget(makeStatMetric(tr("累计生成/评估"), "generatedNodes", generatedNodesLabel_));
    statsRow->addWidget(makeStatMetric(tr("剪枝分支"), "prunedNodes", prunedNodesLabel_));
    statsRow->addStretch(1);
    statsLayout->addLayout(statsRow);
    layout->addWidget(stats);

    // 当前分配路径
    auto* pathFrame = new QFrame;
    pathFrame->setProperty("role", "panel");
    auto* pathLayout = new QVBoxLayout(pathFrame);
    pathLayout->setContentsMargins(15, 11, 15, 12);
    pathLayout->setSpacing(7);
    auto* pathTitle = new QLabel(tr("当前分配路径"));
    pathTitle->setProperty("role", "sectionTitle");
    pathLayout->addWidget(pathTitle);
    pathTable_ = new QTableWidget(0, 2);
    pathTable_->setObjectName(QStringLiteral("currentPath"));
    pathTable_->setAccessibleName(tr("当前分配路径"));
    pathTable_->setHorizontalHeaderLabels({tr("任务"), tr("人员")});
    pathTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    pathTable_->horizontalHeader()->setMinimumHeight(31);
    pathTable_->verticalHeader()->setDefaultSectionSize(31);
    pathTable_->verticalHeader()->hide();
    pathTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    pathTable_->setAlternatingRowColors(true);
    pathTable_->setShowGrid(false);
    pathLayout->addWidget(pathTable_, 1);
    layout->addWidget(pathFrame, 1);

    // 搜索事件日志
    auto* logFrame = new QFrame;
    logFrame->setProperty("role", "panel");
    auto* logLayout = new QVBoxLayout(logFrame);
    logLayout->setContentsMargins(15, 11, 15, 12);
    logLayout->setSpacing(7);
    auto* logTitle = new QLabel(tr("搜索事件"));
    logTitle->setProperty("role", "sectionTitle");
    logLayout->addWidget(logTitle);
    eventLog_ = new QPlainTextEdit;
    eventLog_->setObjectName(QStringLiteral("eventLog"));
    eventLog_->setAccessibleName(logTitle->text());
    eventLog_->setReadOnly(true);
    eventLog_->setMaximumBlockCount(2000);
    eventLog_->setMinimumHeight(110);
    logLayout->addWidget(eventLog_, 1);
    layout->addWidget(logFrame, 1);

    // 播放与取消控件
    auto* controls = new QHBoxLayout;
    controls->setSpacing(8);
    playButton_ = new QPushButton(tr("播放"));
    playButton_->setObjectName(QStringLiteral("playButton"));
    playButton_->setProperty("role", "primary");
    pauseButton_ = new QPushButton(tr("暂停"));
    pauseButton_->setObjectName(QStringLiteral("pauseButton"));
    stepButton_ = new QPushButton(tr("单步"));
    stepButton_->setObjectName(QStringLiteral("stepButton"));
    cancelButton_ = new QPushButton(tr("取消求解"));
    cancelButton_->setObjectName(QStringLiteral("cancelButton"));
    controls->addWidget(playButton_);
    controls->addWidget(pauseButton_);
    controls->addWidget(stepButton_);
    controls->addStretch(1);
    controls->addWidget(cancelButton_);
    layout->addLayout(controls);

    playbackTimer_ = new QTimer(this);
    playbackTimer_->setInterval(350);
    connect(playButton_, &QPushButton::clicked, this, &SearchPanel::startPlayback);
    connect(pauseButton_, &QPushButton::clicked, this, &SearchPanel::pausePlayback);
    connect(stepButton_, &QPushButton::clicked, this, &SearchPanel::stepForward);
    connect(cancelButton_, &QPushButton::clicked, this, &SearchPanel::cancelRequested);
    connect(playbackTimer_, &QTimer::timeout, this, &SearchPanel::advancePlayback);

    page_style::apply(*this);
    reset();
    setMode(mode_);
}

void SearchPanel::reset() {
    if (playbackTimer_) {
        playbackTimer_->stop();
    }
    playing_ = false;
    running_ = false;
    liveEvents_ = false;
    events_.clear();
    eventsTruncated_ = false;
    hasFinalStatistics_ = false;
    finalExpandedNodes_ = 0;
    finalGeneratedNodes_ = 0;
    finalPrunedBranches_ = 0;
    finalBestCost_ = 0;
    hasFinalBest_ = false;
    rebuildTo(0);
    status_->setText(tr("等待求解。"));
    updatePlaybackButtons();
}

void SearchPanel::setMode(SolveMode mode) {
    mode_ = mode;
    modeLabel_->setText(QString::fromUtf8(solveModeName(mode)));
}

void SearchPanel::setRunning(bool running) {
    running_ = running;
    if (running_) {
        pausePlayback();
        status_->setText(tr("求解中…"));
    } else if (status_->text() == tr("求解中…")) {
        status_->setText(tr("求解结束。"));
    }
    updatePlaybackButtons();
}

void SearchPanel::setStatistics(const AssignmentResult& result) {
    hasFinalStatistics_ = true;
    finalExpandedNodes_ = result.expandedNodes;
    finalGeneratedNodes_ = result.generatedNodes;
    finalPrunedBranches_ = result.prunedBranches;
    finalBestCost_ = result.minCost;
    hasFinalBest_ = result.feasible;
    liveEvents_ = false;
    refreshStatistics();
    QString message;
    switch (result.status) {
        case SolveStatus::Completed:
            message = tr("求解完成。");
            break;
        case SolveStatus::Cancelled:
            message = tr("求解已取消。");
            break;
        case SolveStatus::InvalidInput:
            message = tr("输入无效，无法求解。");
            break;
        case SolveStatus::NotRun:
            message = tr("等待求解。");
            break;
    }
    if (result.eventsTruncated) {
        message += tr("事件记录已按上限截断。");
    }
    status_->setText(message);
}

// 一次替换整段事件记录。视图中的位置、费用和路径都应回到这一段自己的起点。
void SearchPanel::setEvents(const std::vector<SearchEvent>& events, bool truncated) {
    events_ = events;
    eventsTruncated_ = truncated;
    liveEvents_ = false;
    rebuildTo(0);
    if (events_.empty()) {
        status_->setText(tr("没有可播放的搜索事件。"));
    } else {
        QString message = tr("已载入 %1 条事件，点击“播放”逐步查看。").arg(events_.size());
        if (eventsTruncated_) {
            message += tr("事件已按上限截断。");
        }
        status_->setText(message);
    }
    updatePlaybackButtons();
}

void SearchPanel::appendEvent(const SearchEvent& event) {
    if (playing_) {
        pausePlayback();
    }
    liveEvents_ = true;
    events_.push_back(event);
    applyEventToState(event);
    appendLogLine(event);
    stepCount_ = events_.size();
    refreshPathTable();
    refreshStatistics();
    updatePlaybackButtons();
}

void SearchPanel::startPlayback() {
    if (running_ || events_.empty()) {
        return;
    }
    if (stepCount_ >= events_.size()) {
        rebuildTo(0);
    }
    playing_ = true;
    playbackTimer_->start();
    updatePlaybackButtons();
}

void SearchPanel::pausePlayback() {
    playing_ = false;
    playbackTimer_->stop();
    updatePlaybackButtons();
}

void SearchPanel::advancePlayback() {
    if (!playing_) {
        return;
    }
    if (stepCount_ >= events_.size()) {
        pausePlayback();
        return;
    }
    rebuildTo(stepCount_ + 1);
    if (stepCount_ >= events_.size()) {
        pausePlayback();
    }
}

void SearchPanel::stepForward() {
    if (running_ || playing_ || stepCount_ >= events_.size()) {
        return;
    }
    rebuildTo(stepCount_ + 1);
}

// 回退时按事件前缀重新应用状态，省去为每一种动作单独设计逆操作。
void SearchPanel::rebuildTo(std::size_t stepCount) {
    stepCount_ = std::min(stepCount, events_.size());
    path_.clear();
    maxDepth_ = 0;
    currentCost_ = 0;
    bestCost_ = 0;
    hasBest_ = false;
    expandedNodes_ = 0;
    generatedNodes_ = 0;
    prunedBranches_ = 0;
    eventLog_->clear();
    for (std::size_t i = 0; i < stepCount_; ++i) {
        applyEventToState(events_[i]);
        appendLogLine(events_[i]);
    }
    refreshPathTable();
    refreshStatistics();
    updatePlaybackButtons();
}

// 按事件携带的状态更新当前路径，尤其留意剪枝和回溯后的显示。节点总数不能根据日志行数推算。
void SearchPanel::applyEventToState(const SearchEvent& event) {
    path_ = event.path;
    maxDepth_ = std::max(maxDepth_, event.path.size());
    currentCost_ = event.currentCost;
    expandedNodes_ = event.expandedNodes;
    generatedNodes_ = event.generatedNodes;
    prunedBranches_ = event.prunedBranches;
    if (event.kind == SearchEventKind::NewBest) {
        bestCost_ = event.currentCost;
        hasBest_ = true;
    } else if (event.hasBest) {
        bestCost_ = event.bestCost;
        hasBest_ = true;
    }
}

void SearchPanel::refreshPathTable() {
    pathTable_->setRowCount(static_cast<int>(maxDepth_));
    for (std::size_t task = 0; task < maxDepth_; ++task) {
        const auto row = static_cast<int>(task);
        auto* taskItem = new QTableWidgetItem(tr("任务 %1").arg(task + 1));
        const QString personText =
            task < path_.size() ? tr("人员 %1").arg(path_[task] + 1) : tr("未选择");
        auto* personItem = new QTableWidgetItem(personText);
        taskItem->setTextAlignment(Qt::AlignCenter);
        personItem->setTextAlignment(Qt::AlignCenter);
        pathTable_->setItem(row, 0, taskItem);
        pathTable_->setItem(row, 1, personItem);
    }
}

void SearchPanel::refreshStatistics() {
    // 回放未开始（第 0 步）或回放已到末尾时显示求解结束后的最终统计；
    // 回放进行中显示当前步的事件统计；appendEvent() 实时追加时始终显示当前事件统计。
    const bool showFinal = hasFinalStatistics_ && !liveEvents_ &&
                           (stepCount_ == 0 || stepCount_ >= events_.size());
    visitedNodesLabel_->setText(
        QString::number(showFinal ? finalExpandedNodes_ : expandedNodes_));
    generatedNodesLabel_->setText(
        QString::number(showFinal ? finalGeneratedNodes_ : generatedNodes_));
    prunedNodesLabel_->setText(
        QString::number(showFinal ? finalPrunedBranches_ : prunedBranches_));
    currentCostLabel_->setText(QString::number(showFinal ? 0 : currentCost_));
    if (showFinal) {
        bestCostLabel_->setText(hasFinalBest_ ? QString::number(finalBestCost_)
                                              : QStringLiteral("—"));
    } else {
        bestCostLabel_->setText(hasBest_ ? QString::number(bestCost_)
                                         : QStringLiteral("—"));
    }
}

void SearchPanel::updatePlaybackButtons() {
    const std::size_t eventCount = events_.size();
    playButton_->setEnabled(!running_ && !playing_ && eventCount > 0);
    pauseButton_->setEnabled(playing_);
    stepButton_->setEnabled(!running_ && !playing_ && stepCount_ < eventCount);
    cancelButton_->setEnabled(running_);
    playButton_->setText(stepCount_ > 0 && stepCount_ < eventCount ? tr("继续") : tr("播放"));
}

QString SearchPanel::describeEvent(const SearchEvent& event) const {
    const QString task = QString::number(event.task + 1);
    const QString person = QString::number(event.person + 1);
    switch (event.kind) {
        case SearchEventKind::EnterNode:
            return tr("进入节点：第 %1 层，当前费用 %2，剩余下界 %3")
                .arg(event.depth)
                .arg(event.currentCost)
                .arg(event.lowerBound);
        case SearchEventKind::ChoosePerson:
            return tr("选人：任务 %1 <- 人员 %2，累计费用 %3")
                .arg(task)
                .arg(person)
                .arg(event.currentCost);
        case SearchEventKind::Backtrack:
            return tr("回溯：撤销任务 %1 的人员 %2").arg(task).arg(person);
        case SearchEventKind::NewBest:
            return tr("发现更优方案：总费用 %1").arg(event.currentCost);
        case SearchEventKind::Prune:
            if (event.pruneReason == PruneReason::LowerBound) {
                return tr("剪枝（下界）：任务 %1 选人员 %2，累计费用 %3，剩余下界 %4，当前最优 %5")
                    .arg(task)
                    .arg(person)
                    .arg(event.currentCost)
                    .arg(event.lowerBound)
                    .arg(event.bestCost);
            }
            return tr("剪枝（上界）：任务 %1 选人员 %2，累计费用 %3，当前最优 %4")
                .arg(task)
                .arg(person)
                .arg(event.currentCost)
                .arg(event.bestCost);
    }
    return tr("未知事件");
}

void SearchPanel::appendLogLine(const SearchEvent& event) {
    eventLog_->appendPlainText(describeEvent(event));
}

} // namespace b5
