#pragma once

#include "../simulation/bank_simulation.hpp"

#include <QWidget>

#include <optional>
#include <vector>

class QComboBox;
class QDateEdit;
class QLabel;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTimer;
class WaitingQueuePanel;

namespace a3 {

// 银行模拟页：选择营业日与窗口数，逐时间点推进模拟，展示窗口状态和等候队列。
// 客户列表由主窗口从成员 1 的录入页推入；模拟结束后把营业日和记录交给成员 4 保存。
class BankSimulationPage : public QWidget {
    Q_OBJECT

public:
    explicit BankSimulationPage(QWidget* parent = nullptr);

    // 主窗口在客户列表变化时调用；启动模拟时使用这份快照，避免运行中被改。
    void setCustomers(std::vector<Customer> customers);

    // 校验并启动模拟；客户列表为空时直接结束（0 条记录）。返回 false 表示没有启动。
    bool startSimulation();

    bool isRunning() const;
    bool hasResult() const;

    // 最近一次模拟的交付结果：营业日 + 按取号编号升序的完整记录。
    const SimulationResult& result() const { return result_; }

    // 已处理到的时间点；尚未推进时为 0，表示 08:00。
    std::optional<int> currentMinute() const;

signals:
    void simulationFinished();
    void saveRequested();

private:
    void setupUi();
    void applyLock(bool locked);
    void tick();
    void finishSimulation();
    void abortSimulation(const std::string& error);
    void refreshClock();
    void refreshWindowTable();
    void refreshQueues();
    void refreshCustomerSummary();
    void refreshWindowChip();
    void refreshRunningStatus();

    std::vector<Customer> customers_;
    BankSimulation simulation_;
    SimulationResult result_;
    bool hasResult_ = false;
    int displayMinute_ = 0;

    QDateEdit* dateEdit_ = nullptr;
    QSpinBox* generalWindowSpin_ = nullptr;
    QSpinBox* specialWindowSpin_ = nullptr;
    QWidget* generalCountGroup_ = nullptr;
    QWidget* specialCountGroup_ = nullptr;
    QComboBox* speedCombo_ = nullptr;
    QPushButton* startButton_ = nullptr;
    QPushButton* saveButton_ = nullptr;
    QLabel* subtitleLabel_ = nullptr;
    QLabel* clockLabel_ = nullptr;
    QLabel* clockDetailLabel_ = nullptr;
    QLabel* windowChip_ = nullptr;
    QLabel* customerChip_ = nullptr;
    QLabel* customerSummaryLabel_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QLabel* windowEmptyLabel_ = nullptr;
    QTableWidget* windowTable_ = nullptr;
    WaitingQueuePanel* queuePanel_ = nullptr;
    QTimer* timer_ = nullptr;
};

} // namespace a3
