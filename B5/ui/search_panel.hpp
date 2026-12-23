// 一次选择、进入、回溯可能是三个事件，所以步数不能直接当作节点数。
// 实现细节见同目录 search_panel.cpp。

#pragma once

#include "model/assignment_result.hpp"

#include <QString>
#include <QWidget>

#include <cstddef>
#include <vector>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QTimer;

namespace b5 {

// 搜索过程面板：显示当前分配路径、已访问节点、剪枝数与搜索事件。
// 小规模演示支持逐步播放、暂停与继续；取消按钮只发出信号，由成员 3 的主窗口转发给求解器。
class SearchPanel final : public QWidget {
    Q_OBJECT

public:
    explicit SearchPanel(QWidget* parent = nullptr);

    // 清空事件、当前路径、统计与播放状态，回到等待求解状态。
    void reset();

    // 设置当前求解策略的展示名称。
    void setMode(SolveMode mode);

    // 主窗口在后台求解期间调用：运行中允许点击取消，结束后恢复播放控件。
    void setRunning(bool running);

    // 用一次求解的结果更新最终统计汇总（不改变已载入事件与回放进度）。
    // 最终统计与回放进度分开保存，后续 setEvents() 不会清空已显示的最终统计。
    void setStatistics(const AssignmentResult& result);

    // 求解完成后载入已记录的事件，只重置回放进度（从第 0 步开始），保留最终统计。
    void setEvents(const std::vector<SearchEvent>& events, bool truncated = false);

    // 求解过程中追加一条事件并实时刷新路径、统计与事件日志。
    void appendEvent(const SearchEvent& event);

signals:
    // 用户点击“取消求解”；由主窗口转发给求解器的取消检查。
    void cancelRequested();

private:
    void startPlayback();
    void pausePlayback();
    void advancePlayback();
    void stepForward();
    void rebuildTo(std::size_t stepCount);
    void applyEventToState(const SearchEvent& event);
    void refreshPathTable();
    void refreshStatistics();
    void updatePlaybackButtons();
    QString describeEvent(const SearchEvent& event) const;
    void appendLogLine(const SearchEvent& event);

    QLabel* modeLabel_ = nullptr;
    QLabel* status_ = nullptr;
    QLabel* visitedNodesLabel_ = nullptr;
    QLabel* generatedNodesLabel_ = nullptr;
    QLabel* prunedNodesLabel_ = nullptr;
    QLabel* currentCostLabel_ = nullptr;
    QLabel* bestCostLabel_ = nullptr;
    QTableWidget* pathTable_ = nullptr;
    QPlainTextEdit* eventLog_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QPushButton* pauseButton_ = nullptr;
    QPushButton* stepButton_ = nullptr;
    QPushButton* cancelButton_ = nullptr;
    QTimer* playbackTimer_ = nullptr;

    SolveMode mode_ = SolveMode::BranchAndBoundDfs;
    std::vector<SearchEvent> events_;
    bool eventsTruncated_ = false;
    std::vector<std::size_t> path_; // 当前展示路径：任务下标 -> 0-based 人员下标
    std::size_t maxDepth_ = 0;      // 表格需要展示的任务行数
    long long currentCost_ = 0;
    long long bestCost_ = 0;
    bool hasBest_ = false;
    std::size_t expandedNodes_ = 0;
    std::size_t generatedNodes_ = 0;
    std::size_t prunedBranches_ = 0;
    std::size_t stepCount_ = 0; // 已应用的事件条数，0 表示尚未开始播放
    bool running_ = false;
    bool playing_ = false;
    bool liveEvents_ = false; // true 表示正在通过 appendEvent() 实时追加事件

    // 求解结束后的最终统计，与回放进度分开保存，setEvents() 只重置回放进度。
    bool hasFinalStatistics_ = false;
    std::size_t finalExpandedNodes_ = 0;
    std::size_t finalGeneratedNodes_ = 0;
    std::size_t finalPrunedBranches_ = 0;
    long long finalBestCost_ = 0;
    bool hasFinalBest_ = false;
};

} // namespace b5
