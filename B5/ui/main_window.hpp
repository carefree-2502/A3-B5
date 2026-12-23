// 工作台有相同的交接过程，入口在 B5Controller。两边使用同一个求解器。
// 实现细节见同目录 main_window.cpp。

#pragma once

#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"

#include <QMainWindow>

#include <atomic>
#include <thread>

class QComboBox;
class QLabel;
class QPushButton;
class QStackedWidget;

namespace b5 {

class CostInputPage;
class PerformancePage;
class ResultPage;
class SearchPanel;

// 主窗口：接入成员 1 的矩阵录入页与结果页、成员 2 的搜索面板，
// 负责选择搜索策略、在后台线程求解、更新界面、取消以及窗口关闭时的任务清理。
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    CostInputPage* costInputPage() const { return inputPage_; }
    ResultPage* resultPage() const { return resultPage_; }
    PerformancePage* performancePage() const { return performancePage_; }

    // 当前选中的搜索策略；读取策略下拉框的数据。
    SolveMode currentMode() const;

    // 是否有后台求解正在进行。
    bool isSolving() const { return solving_.load(); }

    // 成员 2 的搜索面板接入点；传入 nullptr 表示恢复占位提示。
    void setSearchPanel(QWidget* panel);

signals:
    // 求解开始与结束通知：status 为本次结束状态，便于搜索面板与测试联动。
    void solveStarted(b5::SolveMode mode);
    void solveFinished(b5::SolveStatus status);

private:
    void setupUi();
    void startSolve();
    void startComparison();
    void requestCancel();
    void onMatrixChanged();
    void updateControls();
    void finishSolve(const AssignmentResult& result, SolveMode mode);

    CostInputPage* inputPage_ = nullptr;
    ResultPage* resultPage_ = nullptr;
    PerformancePage* performancePage_ = nullptr;
    QComboBox* modeCombo_ = nullptr;
    QPushButton* solveButton_ = nullptr;
    QPushButton* cancelButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QStackedWidget* searchStack_ = nullptr;
    QLabel* searchPlaceholder_ = nullptr;
    QWidget* searchPanel_ = nullptr;
    SearchPanel* searchPanelImpl_ = nullptr; // searchPanel_ 为成员 2 的 SearchPanel 时有效

    CostMatrix snapshot_; // 本次求解使用的矩阵快照，只在界面线程读写
    SolveMode activeMode_ = SolveMode::BranchAndBoundDfs;
    std::thread worker_;
    std::atomic<bool> solving_{false};
    std::atomic<bool> cancelRequested_{false};
};

} // namespace b5
