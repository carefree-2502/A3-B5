#include "result_page.hpp"

#include <QAbstractItemView>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

#include <cstddef>
#include <vector>

namespace b5 {

ResultPage::ResultPage(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    status_ = new QLabel;
    status_->setObjectName(QStringLiteral("resultStatus"));
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    layout->addWidget(status_);

    total_ = new QLabel;
    total_->setObjectName(QStringLiteral("minimumTotalCost"));
    layout->addWidget(total_);

    assignments_ = new QTableWidget(0, 3);
    assignments_->setObjectName(QStringLiteral("assignments"));
    assignments_->setAccessibleName(tr("任务分配方案"));
    assignments_->setHorizontalHeaderLabels({tr("任务"), tr("人员"), tr("费用")});
    assignments_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    assignments_->verticalHeader()->hide();
    assignments_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(assignments_, 1);

    auto* unassignedLabel = new QLabel(tr("未分配人员"));
    layout->addWidget(unassignedLabel);
    unassigned_ = new QPlainTextEdit;
    unassigned_->setObjectName(QStringLiteral("unassignedPeople"));
    unassigned_->setAccessibleName(unassignedLabel->text());
    unassigned_->setReadOnly(true);
    unassigned_->setMaximumHeight(90);
    layout->addWidget(unassigned_);
    clear();
}

void ResultPage::setCompletedResult(const CostMatrix& matrix, const AssignmentResult& result) {
    if (!result.feasible || matrix.empty() || result.taskToPerson.size() != matrix.cols()) {
        setError(tr("没有可显示的完整分配方案。"));
        return;
    }

    std::vector<bool> assigned(matrix.rows(), false);
    long long total = 0;
    for (std::size_t task = 0; task < matrix.cols(); ++task) {
        const std::size_t person = result.taskToPerson[task];
        if (person >= matrix.rows() || assigned[person]) {
            setError(tr("分配方案包含无效或重复的人员编号。"));
            return;
        }
        assigned[person] = true;
        total += matrix.at(person, task);
    }
    if (total != result.minCost) {
        setError(tr("分配费用与本次矩阵不一致。"));
        return;
    }

    reset(tr("求解已完成。"));
    total_->setText(tr("最小总费用  %1").arg(result.minCost));
    assignments_->setRowCount(static_cast<int>(matrix.cols()));
    for (std::size_t task = 0; task < matrix.cols(); ++task) {
        const auto row = static_cast<int>(task);
        const std::size_t person = result.taskToPerson[task];
        assignments_->setItem(row, 0, new QTableWidgetItem(tr("任务 %1").arg(task + 1)));
        assignments_->setItem(row, 1, new QTableWidgetItem(tr("人员 %1").arg(person + 1)));
        assignments_->setItem(row, 2,
                              new QTableWidgetItem(QString::number(matrix.at(person, task))));
    }

    QStringList unassignedPeople;
    for (std::size_t person = 0; person < assigned.size(); ++person) {
        if (!assigned[person]) {
            unassignedPeople.append(tr("人员 %1").arg(person + 1));
        }
    }
    unassigned_->setPlainText(unassignedPeople.isEmpty()
                                  ? tr("无")
                                  : unassignedPeople.join(QStringLiteral("、")));
}

void ResultPage::setCancelled() {
    reset(tr("求解已取消。"));
}

void ResultPage::setError(const QString& message) {
    reset(message.isEmpty() ? tr("求解失败。") : message);
}

void ResultPage::clear() {
    reset(tr("等待求解结果。"));
}

void ResultPage::reset(const QString& status) {
    status_->setText(status);
    total_->clear();
    assignments_->setRowCount(0);
    unassigned_->clear();
}

} // namespace b5
