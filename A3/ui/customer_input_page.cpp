#include "customer_input_page.hpp"
#include "member1_style.hpp"

#include "../input/customer_input.hpp"
#include "../model/window.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTime>
#include <QVBoxLayout>

#include <cmath>
#include <sstream>
#include <utility>

namespace a3 {

CustomerInputPage::CustomerInputPage(QWidget* parent)
    : QWidget(parent),
      name_(new QLineEdit(this)),
      arrival_(new QDoubleSpinBox(this)),
      serviceType_(new QComboBox(this)),
      fixedMinutes_(new QDoubleSpinBox(this)),
      sampleCount_(new QSpinBox(this)),
      table_(new QTableWidget(0, 4, this)),
      formHint_(memberPageLabel(QStringLiteral("填写资料后添加客户。"), "Muted")),
      addButton_(new QPushButton(QStringLiteral("添加客户"), this)),
      updateButton_(new QPushButton(QStringLiteral("更新选中客户"), this)),
      cancelEditButton_(new QPushButton(QStringLiteral("取消选中"), this)) {
    applyMemberPageStyle(*this);
    name_->setPlaceholderText(QStringLiteral("输入客户姓名"));
    arrival_->setObjectName(QStringLiteral("arrivalMinute"));
    arrival_->setLocale(QLocale::c());
    arrival_->setDecimals(2);
    arrival_->setRange(0, SimulationConfig::businessMinutes -
                              1.0 / SimulationConfig::timeTicksPerMinute);
    arrival_->setSingleStep(0.5);
    arrival_->setSuffix(QStringLiteral(" 分钟"));
    serviceType_->addItem(QStringLiteral("一般"), static_cast<int>(ServiceType::General));
    serviceType_->addItem(QStringLiteral("特殊"), static_cast<int>(ServiceType::Special));
    fixedMinutes_->setObjectName(QStringLiteral("fixedServiceMinutes"));
    fixedMinutes_->setLocale(QLocale::c());
    fixedMinutes_->setDecimals(2);
    fixedMinutes_->setRange(0, 15);
    fixedMinutes_->setSpecialValueText(QStringLiteral("未指定"));
    sampleCount_->setRange(1, 10000);
    sampleCount_->setValue(10);

    auto* formCard = new QFrame;
    formCard->setObjectName(QStringLiteral("Card"));
    formCard->setMinimumWidth(235);
    auto* form = new QFormLayout;
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    form->setVerticalSpacing(8);
    form->addRow(QStringLiteral("姓名"), name_);
    form->addRow(QStringLiteral("到达时间（08:00 后分钟数）"), arrival_);
    form->addRow(QStringLiteral("业务类型"), serviceType_);
    form->addRow(QStringLiteral("固定样例时长（分钟）"), fixedMinutes_);

    auto* importButton = new QPushButton(QStringLiteral("导入 CSV"), this);
    auto* generateButton = new QPushButton(QStringLiteral("随机生成"), this);
    addButton_->setObjectName(QStringLiteral("Primary"));
    updateButton_->setObjectName(QStringLiteral("Primary"));
    auto* formLayout = new QVBoxLayout(formCard);
    formLayout->setContentsMargins(16, 15, 16, 15);
    formLayout->setSpacing(10);
    formLayout->addWidget(memberPageLabel(QStringLiteral("客户资料"), "SectionTitle"));
    formHint_->setWordWrap(true);
    formLayout->addWidget(formHint_);
    formLayout->addLayout(form);
    formLayout->addWidget(addButton_);
    formLayout->addWidget(updateButton_);
    formLayout->addWidget(cancelEditButton_);
    formLayout->addStretch();

    auto* listCard = new QFrame;
    listCard->setObjectName(QStringLiteral("Card"));
    auto* count = memberPageLabel(QStringLiteral("0 位客户"), "Muted");
    connect(this, &CustomerInputPage::customersChanged, count, [this, count] {
        count->setText(QStringLiteral("%1 位客户").arg(customers_.size()));
    });
    auto* listHeader = new QHBoxLayout;
    listHeader->addWidget(memberPageLabel(QStringLiteral("客户列表"), "SectionTitle"));
    listHeader->addWidget(count);
    listHeader->addStretch();
    listHeader->addWidget(importButton);

    auto* listLayout = new QVBoxLayout(listCard);
    listLayout->setContentsMargins(16, 15, 16, 15);
    listLayout->setSpacing(10);
    listLayout->addLayout(listHeader);
    listLayout->addWidget(table_, 1);
    auto* generation = new QHBoxLayout;
    generation->addWidget(memberPageLabel(QStringLiteral("生成数量"), "Muted"));
    generation->addWidget(sampleCount_);
    generation->addWidget(generateButton);
    generation->addStretch();
    listLayout->addLayout(generation);

    table_->setHorizontalHeaderLabels({QStringLiteral("姓名"), QStringLiteral("到达时间"),
                                       QStringLiteral("业务类型"), QStringLiteral("指定时长")});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->setShowGrid(false);
    table_->verticalHeader()->hide();
    table_->verticalHeader()->setDefaultSectionSize(34);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    auto* content = new QHBoxLayout;
    content->setSpacing(14);
    content->addWidget(formCard, 0);
    content->addWidget(listCard, 1);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 17, 22, 22);
    layout->setSpacing(10);
    layout->addWidget(memberPageLabel(QStringLiteral("客户录入"), "PageTitle"));
    layout->addWidget(memberPageLabel(
        QStringLiteral("到达时间可输入小数，例如 7.5 分钟表示 08:07:30"), "Muted"));
    layout->addLayout(content, 1);

    updateButton_->hide();
    cancelEditButton_->hide();
    connect(addButton_, &QPushButton::clicked, this, [this] { saveCustomer(false); });
    connect(updateButton_, &QPushButton::clicked, this, [this] { saveCustomer(true); });
    connect(cancelEditButton_, &QPushButton::clicked, this, [this] {
        table_->clearSelection();
        name_->setFocus();
    });
    connect(importButton, &QPushButton::clicked, this, &CustomerInputPage::importCsv);
    connect(generateButton, &QPushButton::clicked, this, &CustomerInputPage::generateSample);
    connect(table_, &QTableWidget::itemSelectionChanged, this,
            &CustomerInputPage::loadSelectedCustomer);
}

const std::vector<Customer>& CustomerInputPage::customers() const {
    return customers_;
}

void CustomerInputPage::saveCustomer(bool replaceSelected) {
    const int row = selectedCustomerRow();
    if (replaceSelected != (row >= 0)) {
        return;
    }

    Customer customer;
    customer.name = name_->text().trimmed().toStdString();
    customer.arrivalMinute = arrival_->value();
    customer.serviceType = static_cast<ServiceType>(serviceType_->currentData().toInt());
    if (fixedMinutes_->value() != 0) {
        customer.fixedServiceMinutes = fixedMinutes_->value();
    }

    std::string error;
    if (!validateCustomer(customer, error)) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("客户资料有误"),
                          QString::fromStdString(error));
        return;
    }
    if (replaceSelected) {
        auto& selected = customers_[static_cast<std::size_t>(row)];
        customer.ticketNumber = selected.ticketNumber;
        selected = std::move(customer);
        writeCustomerRow(row);
        name_->setText(QString::fromStdString(selected.name));
        formHint_->setText(QStringLiteral("已更新第 %1 行，可继续修改。").arg(row + 1));
        emit customersChanged();
        return;
    }
    customers_.push_back(std::move(customer));
    const int newRow = table_->rowCount();
    table_->insertRow(newRow);
    writeCustomerRow(newRow);
    clearForm();
    formHint_->setText(QStringLiteral("客户已添加。"));
    emit customersChanged();
}

void CustomerInputPage::importCsv() {
    QFileDialog picker(this);
    picker.setOption(QFileDialog::DontUseNativeDialog);
    picker.setWindowTitle(QStringLiteral("导入客户"));
    picker.setFileMode(QFileDialog::ExistingFile);
    picker.setNameFilter(QStringLiteral("CSV 文件 (*.csv)"));
    picker.setLabelText(QFileDialog::LookIn, QStringLiteral("位置"));
    picker.setLabelText(QFileDialog::FileName, QStringLiteral("文件名"));
    picker.setLabelText(QFileDialog::FileType, QStringLiteral("文件类型"));
    picker.setLabelText(QFileDialog::Accept, QStringLiteral("导入"));
    picker.setLabelText(QFileDialog::Reject, QStringLiteral("取消"));
    applyMemberPageStyle(picker);
    resizeMemberWindow(picker, QSize(720, 480));
    if (picker.exec() != QDialog::Accepted || picker.selectedFiles().isEmpty()) {
        return;
    }
    QFile file(picker.selectedFiles().first());
    if (!file.open(QIODevice::ReadOnly)) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("无法读取文件"),
                          file.errorString());
        return;
    }
    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("无法读取文件"),
                          file.errorString());
        return;
    }
    std::istringstream input(data.toStdString());
    std::string error;
    if (!importCustomersCsv(input, customers_, error)) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("导入失败"),
                          QString::fromStdString(error));
        return;
    }
    refreshTable();
}

void CustomerInputPage::generateSample() {
    std::string error;
    if (!generateCustomers(sampleCount_->value(), customers_, error)) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("生成失败"),
                          QString::fromStdString(error));
        return;
    }
    refreshTable();
}

int CustomerInputPage::selectedCustomerRow() const {
    const auto rows = table_->selectionModel()->selectedRows();
    if (rows.size() != 1 || rows.first().row() < 0 ||
        static_cast<std::size_t>(rows.first().row()) >= customers_.size()) {
        return -1;
    }
    return rows.first().row();
}

void CustomerInputPage::clearForm() {
    name_->clear();
    arrival_->setValue(0);
    serviceType_->setCurrentIndex(0);
    fixedMinutes_->setValue(0);
}

void CustomerInputPage::loadSelectedCustomer() {
    const int row = selectedCustomerRow();
    addButton_->setVisible(row < 0);
    updateButton_->setVisible(row >= 0);
    cancelEditButton_->setVisible(row >= 0);
    if (row < 0) {
        clearForm();
        formHint_->setText(QStringLiteral("填写资料后添加客户。"));
        return;
    }
    formHint_->setText(QStringLiteral("正在编辑第 %1 行。").arg(row + 1));
    const auto& customer = customers_[static_cast<std::size_t>(row)];
    name_->setText(QString::fromStdString(customer.name));
    arrival_->setValue(customer.arrivalMinute);
    serviceType_->setCurrentIndex(serviceType_->findData(static_cast<int>(customer.serviceType)));
    fixedMinutes_->setValue(customer.fixedServiceMinutes.value_or(0));
}

void CustomerInputPage::writeCustomerRow(int row) {
    const auto& customer = customers_[static_cast<std::size_t>(row)];
    const auto type = customer.serviceType == ServiceType::General ? QStringLiteral("一般")
                                                                   : QStringLiteral("特殊");
    const auto duration = customer.fixedServiceMinutes
                              ? QStringLiteral("%1 分钟").arg(*customer.fixedServiceMinutes)
                              : QStringLiteral("—");
    const auto arrivalTime = QTime(SimulationConfig::openingHour, 0)
                                 .addMSecs(std::lround(customer.arrivalMinute * 60000));
    const auto timeFormat = arrivalTime.msec() != 0 ? QStringLiteral("HH:mm:ss.z")
                                                    : QStringLiteral("HH:mm:ss");
    const QString values[] = {QString::fromStdString(customer.name),
                              arrivalTime.toString(timeFormat), type, duration};
    for (int column = 0; column < table_->columnCount(); ++column) {
        if (auto* item = table_->item(row, column)) {
            item->setText(values[column]);
        } else {
            table_->setItem(row, column, new QTableWidgetItem(values[column]));
        }
    }
}

void CustomerInputPage::refreshTable() {
    {
        const QSignalBlocker block(table_);
        table_->clearSelection();
        table_->setRowCount(static_cast<int>(customers_.size()));
        for (int row = 0; row < table_->rowCount(); ++row) {
            writeCustomerRow(row);
        }
    }
    loadSelectedCustomer();
    emit customersChanged();
}

} // namespace a3
