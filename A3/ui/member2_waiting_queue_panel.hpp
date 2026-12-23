// 面板分别展示两队的快照。刷新界面不能调用出队，否则每次重画都会少一位客户。
// 相关接口：WaitingQueuePanel、setQueues、clearQueues。

#pragma once

#include <QWidget>
#include <vector>

#include "../model/customer.hpp"

class QGroupBox;
class QLabel;
class QTableWidget;

// 等候队列面板：只负责展示两条队列的号码、顺序和人数。
// 不参与发号、叫号，数据由模拟页调用 setQueues() 灌入。
class WaitingQueuePanel : public QWidget {
    Q_OBJECT
public:
    explicit WaitingQueuePanel(QWidget* parent = nullptr);

    void setQueues(const std::vector<a3::Customer>& general,
                   const std::vector<a3::Customer>& special);
    void clearQueues();

private:
    void fillQueue(QGroupBox* box, QTableWidget* table, QLabel* emptyLabel,
                   const QString& title, const std::vector<a3::Customer>& customers);

    QGroupBox* generalBox_ = nullptr;
    QGroupBox* specialBox_ = nullptr;
    QTableWidget* generalTable_ = nullptr;
    QTableWidget* specialTable_ = nullptr;
    QLabel* generalEmpty_ = nullptr;
    QLabel* specialEmpty_ = nullptr;
};
