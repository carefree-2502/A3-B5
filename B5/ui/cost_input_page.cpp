#include "cost_input_page.hpp"

#include "input/cost_input.hpp"

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <random>
#include <string>

namespace b5 {
namespace {

constexpr std::size_t kMaxEditableCells = 100000;
constexpr int kMaxCost = std::numeric_limits<int>::max();

QSpinBox* addSpinBox(QGridLayout* layout, int row, int column, const QString& labelText,
                    const char* name, int minimum, int maximum, int initialValue) {
    auto* field = new QSpinBox;
    field->setObjectName(QString::fromLatin1(name));
    field->setRange(minimum, maximum);
    field->setValue(initialValue);
    field->setAccelerated(true);
    auto* label = new QLabel(labelText);
    label->setBuddy(field);
    layout->addWidget(label, row, column);
    layout->addWidget(field, row, column + 1);
    return field;
}

} // namespace

CostInputPage::CostInputPage(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    auto* dimensions = new QGroupBox(tr("矩阵尺寸"));
    auto* dimensionLayout = new QGridLayout(dimensions);
    people_ = addSpinBox(dimensionLayout, 0, 0, tr("人数"), "personCount", 1,
                         kMaxCostMatrixDimension, 4);
    tasks_ = addSpinBox(dimensionLayout, 0, 2, tr("任务数"), "taskCount", 1,
                        kMaxCostMatrixDimension, 3);
    auto* apply = new QPushButton(tr("应用尺寸"));
    apply->setObjectName(QStringLiteral("applyDimensions"));
    auto* sample = new QPushButton(tr("加载样例"));
    sample->setObjectName(QStringLiteral("loadSample"));
    auto* import = new QPushButton(tr("导入文件"));
    dimensionLayout->addWidget(apply, 0, 4);
    dimensionLayout->addWidget(sample, 1, 0, 1, 2);
    dimensionLayout->addWidget(import, 1, 2, 1, 2);
    layout->addWidget(dimensions);

    auto* random = new QGroupBox(tr("随机生成"));
    auto* randomLayout = new QGridLayout(random);
    minCost_ = addSpinBox(randomLayout, 0, 0, tr("最低费用"), "minCost", 0, kMaxCost, 1);
    maxCost_ = addSpinBox(randomLayout, 0, 2, tr("最高费用"), "maxCost", 0, kMaxCost, 20);
    seed_ = addSpinBox(randomLayout, 1, 0, tr("随机种子"), "seed", 0, kMaxCost, 1);
    auto* generate = new QPushButton(tr("生成矩阵"));
    generate->setObjectName(QStringLiteral("generateMatrix"));
    randomLayout->addWidget(generate, 1, 2, 1, 2);
    layout->addWidget(random);

    auto* hint = new QLabel(
        tr("每行对应一名人员，每列对应一项任务。费用填非负整数，空白格需要补齐。"));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    matrix_ = new QTableWidget;
    matrix_->setObjectName(QStringLiteral("costMatrix"));
    matrix_->setAccessibleName(tr("费用矩阵"));
    matrix_->setSelectionMode(QAbstractItemView::SingleSelection);
    matrix_->horizontalHeader()->setDefaultSectionSize(96);
    resizeTable(people_->value(), tasks_->value());
    layout->addWidget(matrix_, 1);
    status_ = new QLabel;
    status_->setObjectName(QStringLiteral("inputStatus"));
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    layout->addWidget(status_);

    connect(apply, &QPushButton::clicked, this, &CostInputPage::applyDimensions);
    connect(sample, &QPushButton::clicked, this, &CostInputPage::loadSample);
    connect(import, &QPushButton::clicked, this, &CostInputPage::chooseFile);
    connect(generate, &QPushButton::clicked, this, &CostInputPage::generateMatrix);
    connect(matrix_, &QTableWidget::cellChanged, this, [this] {
        status_->clear();
        emit matrixChanged();
    });
}

bool CostInputPage::validateDimensions(int people, int tasks, QString& errorMessage) const {
    if (people < tasks) {
        errorMessage = tr("人数不能少于任务数。");
        return false;
    }
    if (static_cast<std::size_t>(people) * static_cast<std::size_t>(tasks) >
        kMaxEditableCells) {
        errorMessage = tr("表格最多支持 %1 个费用单元格。").arg(kMaxEditableCells);
        return false;
    }
    return true;
}

void CostInputPage::resizeTable(int people, int tasks) {
    matrix_->setRowCount(people);
    matrix_->setColumnCount(tasks);
    QStringList taskHeaders;
    for (int task = 1; task <= tasks; ++task) {
        taskHeaders.append(tr("任务 %1").arg(task));
    }
    QStringList personHeaders;
    for (int person = 1; person <= people; ++person) {
        personHeaders.append(tr("人员 %1").arg(person));
    }
    matrix_->setHorizontalHeaderLabels(taskHeaders);
    matrix_->setVerticalHeaderLabels(personHeaders);
}

void CostInputPage::applyDimensions() {
    QString errorMessage;
    const int people = people_->value();
    const int tasks = tasks_->value();
    if (!validateDimensions(people, tasks, errorMessage)) {
        status_->setText(errorMessage);
        return;
    }
    status_->clear();
    if (matrix_->rowCount() == people && matrix_->columnCount() == tasks) {
        return;
    }
    const QSignalBlocker blocked(matrix_);
    resizeTable(people, tasks);
    emit matrixChanged();
}

std::optional<CostMatrix> CostInputPage::matrixSnapshot(QString& errorMessage) {
    errorMessage.clear();
    const int people = people_->value();
    const int tasks = tasks_->value();
    if (!validateDimensions(people, tasks, errorMessage)) {
        status_->setText(errorMessage);
        return std::nullopt;
    }
    if (matrix_->rowCount() != people || matrix_->columnCount() != tasks) {
        errorMessage = tr("请先应用新的矩阵尺寸。");
        status_->setText(errorMessage);
        return std::nullopt;
    }

    CostMatrix snapshot(static_cast<std::size_t>(people), static_cast<std::size_t>(tasks));
    for (int row = 0; row < people; ++row) {
        for (int column = 0; column < tasks; ++column) {
            const auto* cell = matrix_->item(row, column);
            const QString text = cell ? cell->text().trimmed() : QString{};
            bool ok = false;
            const int cost = text.toInt(&ok);
            if (!ok || cost < 0) {
                errorMessage = text.isEmpty()
                    ? tr("人员 %1、任务 %2 的费用尚未填写。").arg(row + 1).arg(column + 1)
                    : tr("人员 %1、任务 %2 的费用须为 0 到 %3 之间的整数。")
                          .arg(row + 1).arg(column + 1).arg(kMaxCost);
                matrix_->setCurrentCell(row, column);
                matrix_->setFocus();
                status_->setText(errorMessage);
                return std::nullopt;
            }
            snapshot.at(static_cast<std::size_t>(row), static_cast<std::size_t>(column)) = cost;
        }
    }
    status_->clear();
    return snapshot;
}

bool CostInputPage::importFile(const QString& path, QString& errorMessage) {
    const QByteArray utf8Path = path.toUtf8();
    std::ifstream file(std::filesystem::u8path(utf8Path.constData()), std::ios::binary);
    if (!file.is_open()) {
        errorMessage = tr("无法打开文件 %1。").arg(path);
        return false;
    }

    CostMatrix imported;
    std::string reason;
    if (!readCostMatrix(file, imported, reason, kMaxEditableCells)) {
        errorMessage = QString::fromStdString(reason);
        return false;
    }

    errorMessage.clear();
    replaceMatrix(imported);
    return true;
}

void CostInputPage::setSamplePath(const QString& path) {
    samplePath_ = path;
}

void CostInputPage::setEditingLocked(bool locked) {
    setEnabled(!locked);
}

void CostInputPage::replaceMatrix(const CostMatrix& matrix) {
    const QSignalBlocker blocked(matrix_);
    people_->setValue(static_cast<int>(matrix.rows()));
    tasks_->setValue(static_cast<int>(matrix.cols()));
    resizeTable(people_->value(), tasks_->value());
    for (int row = 0; row < matrix_->rowCount(); ++row) {
        for (int column = 0; column < matrix_->columnCount(); ++column) {
            const int cost = matrix.at(static_cast<std::size_t>(row), static_cast<std::size_t>(column));
            matrix_->setItem(row, column, new QTableWidgetItem(QString::number(cost)));
        }
    }
    status_->clear();
    emit matrixChanged();
}

void CostInputPage::chooseFile() {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("导入费用矩阵"), {}, tr("文本文件 (*.txt);;所有文件 (*)"));
    if (!path.isEmpty()) {
        QString errorMessage;
        if (!importFile(path, errorMessage)) {
            status_->setText(errorMessage);
        }
    }
}

void CostInputPage::loadSample() {
    QString path = samplePath_;
    if (path.isEmpty()) {
        const QStringList candidates = {
            QCoreApplication::applicationDirPath() + QStringLiteral("/data/assignment.txt"),
            QStringLiteral("B5/data/assignment.txt"),
            QStringLiteral("data/assignment.txt"),
        };
        for (const auto& candidate : candidates) {
            if (QFileInfo(candidate).isFile()) {
                path = candidate;
                break;
            }
        }
    }
    if (path.isEmpty()) {
        status_->setText(tr("找不到样例文件，请通过“导入文件”选择 assignment.txt。"));
        return;
    }
    QString errorMessage;
    if (!importFile(path, errorMessage)) {
        status_->setText(errorMessage);
    }
}

void CostInputPage::generateMatrix() {
    QString errorMessage;
    const int people = people_->value();
    const int tasks = tasks_->value();
    if (!validateDimensions(people, tasks, errorMessage)) {
        status_->setText(errorMessage);
        return;
    }
    const int minimum = minCost_->value();
    const int maximum = maxCost_->value();
    if (minimum > maximum) {
        status_->setText(tr("最低费用不能高于最高费用。"));
        return;
    }
    std::mt19937 engine(static_cast<std::mt19937::result_type>(seed_->value()));
    const std::uint64_t span = std::uint64_t(maximum - minimum) + 1;
    // 丢弃不能均分的尾段，使种子到矩阵的映射不依赖标准库的分布实现。
    const std::uint64_t range = std::uint64_t(std::mt19937::max()) + 1;
    const std::uint64_t limit = range - range % span;
    CostMatrix generated(static_cast<std::size_t>(people), static_cast<std::size_t>(tasks));
    for (std::size_t row = 0; row < generated.rows(); ++row) {
        for (std::size_t column = 0; column < generated.cols(); ++column) {
            std::uint64_t draw = 0;
            do {
                draw = engine();
            } while (draw >= limit);
            generated.at(row, column) = minimum + static_cast<int>(draw % span);
        }
    }
    replaceMatrix(generated);
}

} // namespace b5
