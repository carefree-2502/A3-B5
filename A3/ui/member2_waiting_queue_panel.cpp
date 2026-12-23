// 面板分别展示两队的快照。刷新界面不能调用出队，否则每次重画都会少一位客户。

#include "member2_waiting_queue_panel.hpp"

#include <QAbstractItemView>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QString>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {

// 号码至少补齐三位：1 -> 001，超过 999 时完整显示。
QString formatTicket(int number) {
    return QString::number(number).rightJustified(3, QChar('0'));
}

QTableWidget* createTable() {
    auto* table = new QTableWidget(0, 3);
    table->setHorizontalHeaderLabels(
        {QStringLiteral("序号"), QStringLiteral("号码"), QStringLiteral("姓名")});
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setFocusPolicy(Qt::NoFocus);
    table->setAlternatingRowColors(true);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table->setMinimumHeight(96);
    return table;
}

} // namespace

WaitingQueuePanel::WaitingQueuePanel(QWidget* parent)
    : QWidget(parent) {
    auto buildGroup = [this](QGroupBox*& box, QTableWidget*& table, QLabel*& emptyLabel) {
        box = new QGroupBox(this);
        table = createTable();
        emptyLabel = new QLabel(QStringLiteral("暂无客户"), this);
        emptyLabel->setAlignment(Qt::AlignCenter);
        emptyLabel->setEnabled(false); // 灰色提示，避免看起来像可点击内容

        auto* boxLayout = new QVBoxLayout(box);
        boxLayout->setContentsMargins(12, 10, 12, 12);
        boxLayout->addWidget(table);
        boxLayout->addWidget(emptyLabel);
    };

    buildGroup(generalBox_, generalTable_, generalEmpty_);
    buildGroup(specialBox_, specialTable_, specialEmpty_);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);
    layout->addWidget(generalBox_);
    layout->addWidget(specialBox_);

    clearQueues();
}

void WaitingQueuePanel::setQueues(const std::vector<a3::Customer>& general,
                                  const std::vector<a3::Customer>& special) {
    fillQueue(generalBox_, generalTable_, generalEmpty_, QStringLiteral("一般队列"), general);
    fillQueue(specialBox_, specialTable_, specialEmpty_, QStringLiteral("特殊队列"), special);
}

void WaitingQueuePanel::clearQueues() {
    setQueues({}, {});
}

void WaitingQueuePanel::fillQueue(QGroupBox* box, QTableWidget* table, QLabel* emptyLabel,
                                  const QString& title,
                                  const std::vector<a3::Customer>& customers) {
    box->setTitle(QStringLiteral("%1（%2 人）").arg(title).arg(customers.size()));

    table->setRowCount(static_cast<int>(customers.size()));
    for (int row = 0; row < table->rowCount(); ++row) {
        const a3::Customer& customer = customers[static_cast<std::size_t>(row)];
        table->setItem(row, 0, new QTableWidgetItem(QString::number(row + 1)));
        table->setItem(row, 1, new QTableWidgetItem(formatTicket(customer.ticketNumber)));
        table->setItem(row, 2,
                       new QTableWidgetItem(customer.name.empty()
                                                ? QStringLiteral("（未填写）")
                                                : QString::fromStdString(customer.name)));
    }

    const bool empty = customers.empty();
    table->setVisible(!empty);
    emptyLabel->setVisible(empty);
}
