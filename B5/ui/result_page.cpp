// 完整方案按任务列出单项费用，剩余人员单独列出。如果求解取消或输入被改动，就不能继续显示旧答案。

#include "result_page.hpp"

#include "page_style.hpp"

#include <QAbstractItemView>
#include <QFrame>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

#include <cstddef>
#include <vector>

namespace b5 {

ResultPage::ResultPage(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("b5ResultPage"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 20);
    layout->setSpacing(10);
    auto* title = new QLabel(tr("分配结果"));
    title->setProperty("role", "pageTitle");
    layout->addWidget(title);

    auto* summary = new QFrame;
    summary->setProperty("role", "summary");
    summary->setMinimumHeight(76);
    auto* summaryLayout = new QHBoxLayout(summary);
    summaryLayout->setContentsMargins(18, 6, 18, 6);
    status_ = new QLabel;
    status_->setObjectName(QStringLiteral("resultStatus"));
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    summaryLayout->addWidget(status_, 1);

    totalMetric_ = new QWidget;
    auto* metricLayout = new QVBoxLayout(totalMetric_);
    metricLayout->setContentsMargins(0, 0, 0, 0);
    metricLayout->setSpacing(0);
    auto* totalLabel = new QLabel(tr("最小总费用"));
    totalLabel->setAlignment(Qt::AlignRight);
    metricLayout->addWidget(totalLabel);
    total_ = new QLabel;
    total_->setObjectName(QStringLiteral("minimumTotalCost"));
    total_->setAccessibleName(totalLabel->text());
    total_->setAlignment(Qt::AlignRight);
    metricLayout->addWidget(total_);
    summaryLayout->addWidget(totalMetric_);
    layout->addWidget(summary);

    auto* details = new QFrame;
    details->setProperty("role", "panel");
    auto* detailsLayout = new QVBoxLayout(details);
    detailsLayout->setContentsMargins(15, 11, 15, 12);
    detailsLayout->setSpacing(7);
    auto* detailsTitle = new QLabel(tr("分配明细"));
    detailsTitle->setProperty("role", "sectionTitle");
    detailsLayout->addWidget(detailsTitle);
    assignments_ = new QTableWidget(0, 3);
    assignments_->setObjectName(QStringLiteral("assignments"));
    assignments_->setAccessibleName(tr("任务分配方案"));
    assignments_->setHorizontalHeaderLabels({tr("任务"), tr("人员"), tr("费用")});
    assignments_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    assignments_->horizontalHeader()->setMinimumHeight(31);
    assignments_->verticalHeader()->setDefaultSectionSize(31);
    assignments_->verticalHeader()->hide();
    assignments_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    assignments_->setAlternatingRowColors(true);
    assignments_->setShowGrid(false);
    detailsLayout->addWidget(assignments_, 1);
    layout->addWidget(details, 1);

    auto* remaining = new QFrame;
    remaining->setProperty("role", "panel");
    auto* remainingLayout = new QHBoxLayout(remaining);
    remainingLayout->setContentsMargins(15, 8, 15, 8);
    remainingLayout->setSpacing(12);
    auto* unassignedLabel = new QLabel(tr("未分配人员"));
    unassignedLabel->setProperty("role", "sectionTitle");
    remainingLayout->addWidget(unassignedLabel);
    unassigned_ = new QPlainTextEdit;
    unassigned_->setObjectName(QStringLiteral("unassignedPeople"));
    unassigned_->setAccessibleName(unassignedLabel->text());
    unassigned_->setReadOnly(true);
    unassigned_->setFixedHeight(34);
    remainingLayout->addWidget(unassigned_, 1);
    layout->addWidget(remaining);
    page_style::apply(*this);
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
    total_->setText(QString::number(result.minCost));
    totalMetric_->show();
    assignments_->setRowCount(static_cast<int>(matrix.cols()));
    for (std::size_t task = 0; task < matrix.cols(); ++task) {
        const auto row = static_cast<int>(task);
        const std::size_t person = result.taskToPerson[task];
        auto* taskItem = new QTableWidgetItem(tr("任务 %1").arg(task + 1));
        auto* personItem = new QTableWidgetItem(tr("人员 %1").arg(person + 1));
        auto* costItem = new QTableWidgetItem(QString::number(matrix.at(person, task)));
        taskItem->setTextAlignment(Qt::AlignCenter);
        personItem->setTextAlignment(Qt::AlignCenter);
        costItem->setTextAlignment(Qt::AlignCenter);
        assignments_->setItem(row, 0, taskItem);
        assignments_->setItem(row, 1, personItem);
        assignments_->setItem(row, 2, costItem);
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
    totalMetric_->hide();
    assignments_->setRowCount(0);
    unassigned_->clear();
}

} // namespace b5
