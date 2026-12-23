// 在这里选择重复次数和超时上限。留意每一种策略完成后怎样增加一行，以及中途取消时哪些数据有效。
// 相关接口：PerformancePage、startComparison、requestCancel。

#pragma once

#include "model/performance.hpp"

#include <QWidget>

#include <atomic>
#include <thread>

class QLabel;
class QPushButton;
class QSpinBox;
class QTableWidget;

namespace b5 {

// 性能对比页：对同一份矩阵快照依次运行四种策略，展示最优费用、节点计数与中位数耗时。
// 不显示搜索过程事件；只统计求解调用本身的耗时；超时与取消单独标记。
class PerformancePage final : public QWidget {
    Q_OBJECT

public:
    explicit PerformancePage(QWidget* parent = nullptr);
    ~PerformancePage() override;

    // 用主窗口提供的矩阵快照开始对比；正在运行或矩阵不可用时返回 false。
    bool startComparison(const CostMatrix& snapshot);
    void requestCancel();
    bool isRunning() const { return running_.load(); }
    const PerformanceReport& report() const { return report_; }

    // 显示一条状态说明（例如主窗口报告无法取得矩阵快照的原因）。
    void setStatusMessage(const QString& text);

    // 清空旧的性能对比结果（运行中不执行），供主窗口在费用矩阵被修改后调用。
    void clearResults();

    // 外部（主窗口求解）占用时禁用「开始对比」。
    void setStartEnabled(bool enabled);

signals:
    // 用户点击「开始对比」时发出，由主窗口取矩阵快照后调用 startComparison。
    void comparisonRequested();
    void runningChanged(bool running);
    void comparisonFinished(const b5::PerformanceReport& report);

private:
    void setupUi();
    void updateControls();
    void resetTable();
    void showRow(const PerformanceRow& row);
    void finishComparison(const PerformanceReport& report);

    QSpinBox* repetitionsSpin_ = nullptr;
    QSpinBox* timeoutSpin_ = nullptr;
    QPushButton* startButton_ = nullptr;
    QPushButton* cancelButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QLabel* summaryLabel_ = nullptr;
    QTableWidget* table_ = nullptr;

    PerformanceReport report_;
    std::thread worker_;
    std::atomic<bool> running_{false};
    std::atomic<bool> cancelRequested_{false};
    bool startEnabled_ = true;
};

} // namespace b5
