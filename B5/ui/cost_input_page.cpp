// 表格是一份可编辑草稿。开始计算前读出独立矩阵并检查维度与费用，计算期间锁住编辑入口。

#include "cost_input_page.hpp"

#include "input/cost_input.hpp"
#include "page_style.hpp"

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QHBoxLayout>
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
    setObjectName(QStringLiteral("b5CostInputPage"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 20);
    layout->setSpacing(14);

    auto* header = new QHBoxLayout;
    auto* title = new QLabel(tr("费用矩阵"));
    title->setProperty("role", "pageTitle");
    header->addWidget(title, 1);
    auto* sample = new QPushButton(tr("加载样例"));
    sample->setObjectName(QStringLiteral("loadSample"));
    auto* import = new QPushButton(tr("导入文件"));
    header->addWidget(sample);
    header->addWidget(import);
    layout->addLayout(header);

    auto* body = new QHBoxLayout;
    body->setSpacing(14);
    auto* editor = new QFrame;
    editor->setProperty("role", "panel");
    auto* editorLayout = new QVBoxLayout(editor);
    editorLayout->setContentsMargins(15, 14, 15, 15);
    editorLayout->setSpacing(10);
    auto* editorHeading = new QHBoxLayout;
    auto* matrixTitle = new QLabel(tr("矩阵编辑"));
    matrixTitle->setProperty("role", "sectionTitle");
    editorHeading->addWidget(matrixTitle, 1);
    dimensionsLabel_ = new QLabel;
    dimensionsLabel_->setProperty("role", "count");
    editorHeading->addWidget(dimensionsLabel_);
    editorLayout->addLayout(editorHeading);

    auto* dimensionLayout = new QGridLayout;
    dimensionLayout->setHorizontalSpacing(8);
    people_ = addSpinBox(dimensionLayout, 0, 0, tr("人数"), "personCount", 1,
                         kMaxCostMatrixDimension, 4);
    tasks_ = addSpinBox(dimensionLayout, 0, 2, tr("任务数"), "taskCount", 1,
                        kMaxCostMatrixDimension, 3);
    auto* apply = new QPushButton(tr("应用尺寸"));
    apply->setObjectName(QStringLiteral("applyDimensions"));
    dimensionLayout->addWidget(apply, 0, 4);
    dimensionLayout->setColumnStretch(1, 1);
    dimensionLayout->setColumnStretch(3, 1);
    editorLayout->addLayout(dimensionLayout);

    matrix_ = new QTableWidget;
    matrix_->setObjectName(QStringLiteral("costMatrix"));
    matrix_->setAccessibleName(tr("费用矩阵"));
    matrix_->setSelectionMode(QAbstractItemView::SingleSelection);
    matrix_->setAlternatingRowColors(true);
    matrix_->horizontalHeader()->setDefaultSectionSize(88);
    matrix_->horizontalHeader()->setMinimumHeight(31);
    matrix_->verticalHeader()->setDefaultSectionSize(34);
    auto* cellPrototype = new QTableWidgetItem;
    cellPrototype->setTextAlignment(Qt::AlignCenter);
    matrix_->setItemPrototype(cellPrototype);
    resizeTable(people_->value(), tasks_->value());
    editorLayout->addWidget(matrix_, 1);

    auto* hint = new QLabel(tr("行代表人员，列代表任务。请填满所有费用，允许填 0。"));
    hint->setProperty("role", "secondary");
    hint->setWordWrap(true);
    editorLayout->addWidget(hint);
    body->addWidget(editor, 1);

    auto* random = new QFrame;
    random->setProperty("role", "panel");
    auto* randomLayout = new QGridLayout(random);
    randomLayout->setContentsMargins(15, 14, 15, 15);
    randomLayout->setSpacing(9);
    auto* randomTitle = new QLabel(tr("随机生成"));
    randomTitle->setProperty("role", "sectionTitle");
    randomLayout->addWidget(randomTitle, 0, 0, 1, 2);
    minCost_ = addSpinBox(randomLayout, 1, 0, tr("最低费用"), "minCost", 0, kMaxCost, 1);
    maxCost_ = addSpinBox(randomLayout, 2, 0, tr("最高费用"), "maxCost", 0, kMaxCost, 20);
    seed_ = addSpinBox(randomLayout, 3, 0, tr("随机种子"), "seed", 0, kMaxCost, 1);
    auto* generate = new QPushButton(tr("生成矩阵"));
    generate->setObjectName(QStringLiteral("generateMatrix"));
    generate->setProperty("role", "primary");
    randomLayout->addWidget(generate, 4, 0, 1, 2);
    auto* randomHint = new QLabel(tr("保持参数和种子相同，即可复现同一矩阵。"));
    randomHint->setProperty("role", "secondary");
    randomHint->setWordWrap(true);
    randomLayout->addWidget(randomHint, 5, 0, 1, 2);
    randomLayout->setColumnStretch(1, 1);
    body->addWidget(random, 0, Qt::AlignTop);
    layout->addLayout(body, 1);

    status_ = new QLabel;
    status_->setObjectName(QStringLiteral("inputStatus"));
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    layout->addWidget(status_);
    setStatus();
    page_style::apply(*this);

    connect(apply, &QPushButton::clicked, this, &CostInputPage::applyDimensions);
    connect(sample, &QPushButton::clicked, this, &CostInputPage::loadSample);
    connect(import, &QPushButton::clicked, this, &CostInputPage::chooseFile);
    connect(generate, &QPushButton::clicked, this, &CostInputPage::generateMatrix);
    connect(matrix_, &QTableWidget::cellChanged, this, [this] {
        setStatus();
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
    dimensionsLabel_->setText(tr("%1 人 · %2 项任务").arg(people).arg(tasks));
    matrix_->setRowCount(people);
    matrix_->setColumnCount(tasks);
    matrix_->horizontalHeader()->setSectionResizeMode(
        tasks <= 4 ? QHeaderView::Stretch : QHeaderView::Interactive);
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
        setStatus(errorMessage);
        return;
    }
    setStatus();
    if (matrix_->rowCount() == people && matrix_->columnCount() == tasks) {
        return;
    }
    const QSignalBlocker blocked(matrix_);
    resizeTable(people, tasks);
    emit matrixChanged();
}

// 界面上的单元格可能还没填完。先读取和校验整张表，再把独立的一份矩阵交给后台。
std::optional<CostMatrix> CostInputPage::matrixSnapshot(QString& errorMessage) {
    errorMessage.clear();
    const int people = people_->value();
    const int tasks = tasks_->value();
    if (!validateDimensions(people, tasks, errorMessage)) {
        setStatus(errorMessage);
        return std::nullopt;
    }
    if (matrix_->rowCount() != people || matrix_->columnCount() != tasks) {
        errorMessage = tr("请先应用新的矩阵尺寸。");
        setStatus(errorMessage);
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
                setStatus(errorMessage);
                return std::nullopt;
            }
            snapshot.at(static_cast<std::size_t>(row), static_cast<std::size_t>(column)) = cost;
        }
    }
    setStatus();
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

// 计算期间要锁住所有能换掉矩阵的入口，包括改尺寸、导入和重新生成。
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
            auto* cell = matrix_->itemPrototype()->clone();
            cell->setText(QString::number(cost));
            matrix_->setItem(row, column, cell);
        }
    }
    setStatus();
    emit matrixChanged();
}

void CostInputPage::chooseFile() {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("导入费用矩阵"), {}, tr("文本文件 (*.txt);;所有文件 (*)"));
    if (!path.isEmpty()) {
        QString errorMessage;
        if (!importFile(path, errorMessage)) {
            setStatus(errorMessage);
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
        setStatus(tr("找不到样例文件，请通过“导入文件”选择 assignment.txt。"));
        return;
    }
    QString errorMessage;
    if (!importFile(path, errorMessage)) {
        setStatus(errorMessage);
    }
}

void CostInputPage::generateMatrix() {
    QString errorMessage;
    const int people = people_->value();
    const int tasks = tasks_->value();
    if (!validateDimensions(people, tasks, errorMessage)) {
        setStatus(errorMessage);
        return;
    }
    const int minimum = minCost_->value();
    const int maximum = maxCost_->value();
    if (minimum > maximum) {
        setStatus(tr("最低费用不能高于最高费用。"));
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

void CostInputPage::setStatus(const QString& text) {
    status_->setText(text);
    status_->setVisible(!text.isEmpty());
}

} // namespace b5
