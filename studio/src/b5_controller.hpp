// 回放只移动事件位置。性能对比会重新运行算法，并关闭事件记录以免把绘图准备工作计入耗时。
// 实现细节见同目录 b5_controller.cpp。

#pragma once

#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"
#include "model/performance.hpp"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include <atomic>
#include <optional>
#include <thread>
#include <vector>

namespace studio {

// B5 最佳任务分配工作台控制器：
// 封装矩阵编辑/导入/随机生成、后台多线程受控求解、搜索事件回放与四策略性能对比。
class B5Controller final : public QObject {
    Q_OBJECT

    // 矩阵与编辑状态
    Q_PROPERTY(int personCount READ personCount NOTIFY matrixChanged)
    Q_PROPERTY(int taskCount READ taskCount NOTIFY matrixChanged)
    Q_PROPERTY(QStringList matrixCells READ matrixCells NOTIFY matrixChanged)
    Q_PROPERTY(QString inputNotice READ inputNotice NOTIFY matrixChanged)
    Q_PROPERTY(bool inputNoticeIsError READ inputNoticeIsError NOTIFY matrixChanged)

    // 求解与结果状态
    Q_PROPERTY(int solveMode READ solveMode WRITE setSolveMode NOTIFY solveChanged)
    Q_PROPERTY(bool solving READ solving NOTIFY solveChanged)
    Q_PROPERTY(QString solveStatusText READ solveStatusText NOTIFY solveChanged)
    Q_PROPERTY(bool hasResult READ hasResult NOTIFY solveChanged)
    Q_PROPERTY(bool resultOptimal READ resultOptimal NOTIFY solveChanged)
    Q_PROPERTY(QString minTotalCostText READ minTotalCostText NOTIFY solveChanged)
    Q_PROPERTY(int expandedNodes READ expandedNodes NOTIFY solveChanged)
    Q_PROPERTY(int prunedBranches READ prunedBranches NOTIFY solveChanged)
    Q_PROPERTY(int generatedNodes READ generatedNodes NOTIFY solveChanged)
    Q_PROPERTY(int totalEvents READ totalEvents NOTIFY solveChanged)
    Q_PROPERTY(bool eventsTruncated READ eventsTruncated NOTIFY solveChanged)
    Q_PROPERTY(QVariantList assignmentRows READ assignmentRows NOTIFY solveChanged)
    Q_PROPERTY(QStringList unassignedPersons READ unassignedPersons NOTIFY solveChanged)

    // 搜索回放状态
    Q_PROPERTY(bool hasRecordedPrune READ hasRecordedPrune NOTIFY solveChanged)
    Q_PROPERTY(bool replayPlaying READ replayPlaying NOTIFY replayChanged)
    Q_PROPERTY(int replayStep READ replayStep NOTIFY replayChanged)
    Q_PROPERTY(int replayTotalSteps READ replayTotalSteps NOTIFY replayChanged)
    Q_PROPERTY(int replaySpeedMs READ replaySpeedMs WRITE setReplaySpeedMs NOTIFY replayChanged)
    Q_PROPERTY(QString replaySummaryText READ replaySummaryText NOTIFY replayChanged)
    Q_PROPERTY(QString replayCurrentCostText READ replayCurrentCostText NOTIFY replayChanged)
    Q_PROPERTY(QString replayBestCostText READ replayBestCostText NOTIFY replayChanged)
    Q_PROPERTY(int replayExpanded READ replayExpanded NOTIFY replayChanged)
    Q_PROPERTY(int replayPruned READ replayPruned NOTIFY replayChanged)
    Q_PROPERTY(int replayGenerated READ replayGenerated NOTIFY replayChanged)
    Q_PROPERTY(QVariantList replayLogItems READ replayLogItems NOTIFY replayChanged)

    // 性能对比状态
    Q_PROPERTY(int benchmarkRepetitions READ benchmarkRepetitions WRITE setBenchmarkRepetitions
                   NOTIFY benchmarkChanged)
    Q_PROPERTY(int benchmarkTimeoutMs READ benchmarkTimeoutMs WRITE setBenchmarkTimeoutMs NOTIFY
                   benchmarkChanged)
    Q_PROPERTY(bool benchmarkRunning READ benchmarkRunning NOTIFY benchmarkChanged)
    Q_PROPERTY(QString benchmarkStatus READ benchmarkStatus NOTIFY benchmarkChanged)
    Q_PROPERTY(QString benchmarkSummary READ benchmarkSummary NOTIFY benchmarkChanged)
    Q_PROPERTY(QVariantList benchmarkRows READ benchmarkRows NOTIFY benchmarkChanged)

public:
    explicit B5Controller(QObject* parent = nullptr);
    ~B5Controller() override;

    int personCount() const { return personCount_; }
    int taskCount() const { return taskCount_; }
    QStringList matrixCells() const { return matrixCells_; }
    QString inputNotice() const { return inputNotice_; }
    bool inputNoticeIsError() const { return inputNoticeIsError_; }

    int solveMode() const { return static_cast<int>(solveMode_); }
    Q_INVOKABLE void setSolveMode(int mode);
    bool solving() const { return solving_.load(); }
    QString solveStatusText() const { return solveStatusText_; }
    bool hasResult() const { return hasResult_; }
    bool resultOptimal() const { return resultOptimal_; }
    QString minTotalCostText() const;
    int expandedNodes() const { return static_cast<int>(lastResult_.expandedNodes); }
    int prunedBranches() const { return static_cast<int>(lastResult_.prunedBranches); }
    int generatedNodes() const { return static_cast<int>(lastResult_.generatedNodes); }
    int totalEvents() const { return static_cast<int>(lastResult_.totalEvents); }
    bool eventsTruncated() const { return lastResult_.eventsTruncated; }
    QVariantList assignmentRows() const { return assignmentRows_; }
    QStringList unassignedPersons() const { return unassignedPersons_; }

    bool replayPlaying() const { return replayPlaying_; }
    int replayStep() const { return replayStep_; }
    int replayTotalSteps() const { return static_cast<int>(lastResult_.events.size()); }
    int replaySpeedMs() const { return replaySpeedMs_; }
    Q_INVOKABLE void setReplaySpeedMs(int ms);
    QString replaySummaryText() const { return replaySummaryText_; }
    QString replayCurrentCostText() const { return replayCurrentCostText_; }
    QString replayBestCostText() const { return replayBestCostText_; }
    int replayExpanded() const { return replayExpanded_; }
    int replayPruned() const { return replayPruned_; }
    int replayGenerated() const { return replayGenerated_; }
    QVariantList replayLogItems() const { return replayLogItems_; }

    int benchmarkRepetitions() const { return benchmarkRepetitions_; }
    Q_INVOKABLE void setBenchmarkRepetitions(int count);
    int benchmarkTimeoutMs() const { return benchmarkTimeoutMs_; }
    Q_INVOKABLE void setBenchmarkTimeoutMs(int ms);
    bool benchmarkRunning() const { return benchmarkRunning_.load(); }
    QString benchmarkStatus() const { return benchmarkStatus_; }
    QString benchmarkSummary() const { return benchmarkSummary_; }
    QVariantList benchmarkRows() const;

    // 供 C++ 矢量树与对比图表画布直接读取强类型数据。
    const b5::AssignmentResult& lastResult() const { return lastResult_; }
    const b5::CostMatrix& lastSolvedMatrix() const { return solvedSnapshot_; }
    const b5::PerformanceReport& performanceReport() const { return benchmarkReport_; }

    // 矩阵操作
    Q_INVOKABLE void resizeMatrix(int rows, int cols);
    Q_INVOKABLE void setCellValue(int row, int col, const QString& text);
    Q_INVOKABLE bool loadSampleMatrix();
    Q_INVOKABLE bool importMatrixFile(const QString& fileUrlOrPath);
    Q_INVOKABLE bool generateRandomMatrix(int rows, int cols, int minCost, int maxCost, int seed);

    // 求解与回放操作
    Q_INVOKABLE bool startSolve();
    Q_INVOKABLE bool startSampleReplay();
    bool hasRecordedPrune() const;
    Q_INVOKABLE void seekNextPrune();
    Q_INVOKABLE void cancelSolve();
    Q_INVOKABLE void playReplay();
    Q_INVOKABLE void pauseReplay();
    Q_INVOKABLE void stepForward();
    Q_INVOKABLE void stepBackward();
    Q_INVOKABLE void seekReplay(int step);
    Q_INVOKABLE void resetReplay();

    // 性能对比操作
    Q_INVOKABLE bool startBenchmark();
    Q_INVOKABLE void cancelBenchmark();
    Q_INVOKABLE QString copyMarkdownReport();

signals:
    void matrixChanged();
    void solveChanged();
    void replayChanged();
    void benchmarkChanged();
    void treeDataUpdated();
    void chartDataUpdated();

private:
    std::optional<b5::CostMatrix> buildMatrixSnapshot(QString& error) const;
    void clearSearch();
    void invalidateResults(const QString& reason);
    void finishSolve(const b5::AssignmentResult& result, b5::SolveMode mode);
    void updateReplayProjection();
    void onBenchmarkRowFinished(const b5::PerformanceRow& row);
    void finishBenchmark(const b5::PerformanceReport& report);
    QString resolveSampleMatrixPath() const;

    int personCount_ = 4;
    int taskCount_ = 3;
    QStringList matrixCells_;
    QString inputNotice_;
    bool inputNoticeIsError_ = false;

    b5::SolveMode solveMode_ = b5::SolveMode::BranchAndBoundDfs;
    b5::CostMatrix solvedSnapshot_;
    b5::AssignmentResult lastResult_;
    bool hasResult_ = false;
    bool resultOptimal_ = false;
    QString solveStatusText_;
    QVariantList assignmentRows_;
    QStringList unassignedPersons_;
    std::thread solveWorker_;
    std::atomic<bool> solving_{false};
    std::atomic<bool> solveCancel_{false};

    QTimer replayTimer_;
    bool replayPlaying_ = false;
    int replayStep_ = 0;
    int replaySpeedMs_ = 300;
    QString replaySummaryText_;
    QString replayCurrentCostText_ = QStringLiteral("—");
    QString replayBestCostText_ = QStringLiteral("—");
    int replayExpanded_ = 0;
    int replayPruned_ = 0;
    int replayGenerated_ = 0;
    QVariantList replayLogItems_;

    int benchmarkRepetitions_ = 5;
    int benchmarkTimeoutMs_ = 30000;
    b5::PerformanceReport benchmarkReport_;
    std::vector<b5::PerformanceRow> liveBenchmarkRows_;
    QString benchmarkStatus_;
    QString benchmarkSummary_;
    std::thread benchmarkWorker_;
    std::atomic<bool> benchmarkRunning_{false};
    std::atomic<bool> benchmarkCancel_{false};
};

} // namespace studio
