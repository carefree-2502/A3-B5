// 完整方案按任务列出单项费用，剩余人员单独列出。如果求解取消或输入被改动，就不能继续显示旧答案。
// 相关接口：ResultPage、setCompletedResult、setCancelled。

#pragma once

#include "model/assignment_result.hpp"
#include "model/cost_matrix.hpp"

#include <QString>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QTableWidget;

namespace b5 {

class ResultPage final : public QWidget {
    Q_OBJECT

public:
    explicit ResultPage(QWidget* parent = nullptr);

    // 只在求解成功结束后传入该次运行的矩阵快照和结果。
    void setCompletedResult(const CostMatrix& matrix, const AssignmentResult& result);
    void setCancelled();
    void setError(const QString& message);
    void clear();

private:
    void reset(const QString& status);

    QLabel* status_ = nullptr;
    QLabel* total_ = nullptr;
    QWidget* totalMetric_ = nullptr;
    QTableWidget* assignments_ = nullptr;
    QPlainTextEdit* unassigned_ = nullptr;
};

} // namespace b5
