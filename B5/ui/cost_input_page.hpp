// 表格是一份可编辑草稿。开始计算前读出独立矩阵并检查维度与费用，计算期间锁住编辑入口。
// 相关接口：CostInputPage、matrixSnapshot、importFile。

#pragma once

#include "model/cost_matrix.hpp"

#include <QString>
#include <QWidget>

#include <optional>

class QLabel;
class QSpinBox;
class QTableWidget;

namespace b5 {

class CostInputPage final : public QWidget {
    Q_OBJECT

public:
    explicit CostInputPage(QWidget* parent = nullptr);

    std::optional<CostMatrix> matrixSnapshot(QString& errorMessage);
    bool importFile(const QString& path, QString& errorMessage);
    void setSamplePath(const QString& path);
    void setEditingLocked(bool locked);

signals:
    // 表格内容或尺寸改变后，主窗口可以让旧结果失效。
    void matrixChanged();

private:
    bool validateDimensions(int people, int tasks, QString& errorMessage) const;
    void resizeTable(int people, int tasks);
    void replaceMatrix(const CostMatrix& matrix);
    void applyDimensions();
    void chooseFile();
    void loadSample();
    void generateMatrix();
    void setStatus(const QString& text = {});

    QSpinBox* people_ = nullptr;
    QSpinBox* tasks_ = nullptr;
    QSpinBox* minCost_ = nullptr;
    QSpinBox* maxCost_ = nullptr;
    QSpinBox* seed_ = nullptr;
    QTableWidget* matrix_ = nullptr;
    QLabel* dimensionsLabel_ = nullptr;
    QLabel* status_ = nullptr;
    QString samplePath_;
};

} // namespace b5
