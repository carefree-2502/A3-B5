#include "customer_input_page.hpp"

#include "../input/customer_input.hpp"
#include "../model/window.hpp"

#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <sstream>
#include <utility>

namespace a3 {

CustomerInputPage::CustomerInputPage(QWidget* parent)
    : QWidget(parent),
      name_(new QLineEdit(this)),
      arrival_(new QSpinBox(this)),
      serviceType_(new QComboBox(this)),
      fixedMinutes_(new QSpinBox(this)),
      sampleCount_(new QSpinBox(this)),
      table_(new QTableWidget(0, 4, this)),
      updateButton_(new QPushButton(QStringLiteral("更新选中客户"), this)) {
    arrival_->setRange(0, SimulationConfig::businessMinutes - 1);
    serviceType_->addItem(QStringLiteral("一般"), static_cast<int>(ServiceType::General));
    serviceType_->addItem(QStringLiteral("特殊"), static_cast<int>(ServiceType::Special));
    fixedMinutes_->setRange(0, 15);
    fixedMinutes_->setSpecialValueText(QStringLiteral("未指定"));
    sampleCount_->setRange(1, 10000);
    sampleCount_->setValue(10);

    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("姓名"), name_);
    form->addRow(QStringLiteral("到达时间（08:00 后分钟数）"), arrival_);
    form->addRow(QStringLiteral("业务类型"), serviceType_);
    form->addRow(QStringLiteral("固定样例时长（分钟）"), fixedMinutes_);

    auto* addButton = new QPushButton(QStringLiteral("添加客户"), this);
    auto* importButton = new QPushButton(QStringLiteral("导入 CSV"), this);
    auto* generateButton = new QPushButton(QStringLiteral("随机生成"), this);
    auto* actions = new QHBoxLayout;
    actions->addWidget(addButton);
    actions->addWidget(updateButton_);
    actions->addWidget(importButton);
    actions->addStretch();
    actions->addWidget(new QLabel(QStringLiteral("生成数量"), this));
    actions->addWidget(sampleCount_);
    actions->addWidget(generateButton);

    table_->setHorizontalHeaderLabels({QStringLiteral("姓名"), QStringLiteral("到达分钟"),
                                       QStringLiteral("业务类型"), QStringLiteral("固定样例时长")});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addLayout(actions);
    layout->addWidget(table_);

    updateButton_->setEnabled(false);
    connect(addButton, &QPushButton::clicked, this, [this] { saveCustomer(false); });
    connect(updateButton_, &QPushButton::clicked, this, [this] { saveCustomer(true); });
    connect(importButton, &QPushButton::clicked, this, &CustomerInputPage::importCsv);
    connect(generateButton, &QPushButton::clicked, this, &CustomerInputPage::generateSample);
    connect(table_, &QTableWidget::itemSelectionChanged, this,
            &CustomerInputPage::loadSelectedCustomer);
}

const std::vector<Customer>& CustomerInputPage::customers() const {
    return customers_;
}

void CustomerInputPage::saveCustomer(bool replaceSelected) {
    Customer customer;
    customer.name = name_->text().trimmed().toStdString();
    customer.arrivalMinute = arrival_->value();
    customer.serviceType = static_cast<ServiceType>(serviceType_->currentData().toInt());
    if (fixedMinutes_->value() != 0) {
        customer.fixedServiceMinutes = fixedMinutes_->value();
    }

    std::string error;
    if (!validateCustomer(customer, error)) {
        QMessageBox::warning(this, QStringLiteral("客户资料有误"), QString::fromStdString(error));
        return;
    }
    if (replaceSelected) {
        const int row = table_->currentRow();
        if (row < 0 || table_->selectedItems().isEmpty()) {
            return;
        }
        customers_[static_cast<std::size_t>(row)] = std::move(customer);
    } else {
        customers_.push_back(std::move(customer));
    }
    refreshTable();
}

void CustomerInputPage::importCsv() {
    const auto path = QFileDialog::getOpenFileName(
        this, QStringLiteral("导入客户"), {}, QStringLiteral("CSV 文件 (*.csv)"));
    if (path.isEmpty()) {
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, QStringLiteral("无法读取文件"), file.errorString());
        return;
    }
    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        QMessageBox::warning(this, QStringLiteral("无法读取文件"), file.errorString());
        return;
    }
    std::istringstream input(data.toStdString());
    std::string error;
    if (!importCustomersCsv(input, customers_, error)) {
        QMessageBox::warning(this, QStringLiteral("导入失败"), QString::fromStdString(error));
        return;
    }
    refreshTable();
}

void CustomerInputPage::generateSample() {
    std::string error;
    if (!generateCustomers(sampleCount_->value(), customers_, error)) {
        QMessageBox::warning(this, QStringLiteral("生成失败"), QString::fromStdString(error));
        return;
    }
    refreshTable();
}

void CustomerInputPage::loadSelectedCustomer() {
    const int row = table_->currentRow();
    const bool selected = row >= 0 && !table_->selectedItems().isEmpty();
    updateButton_->setEnabled(selected);
    if (!selected) {
        return;
    }
    const auto& customer = customers_[static_cast<std::size_t>(row)];
    name_->setText(QString::fromStdString(customer.name));
    arrival_->setValue(customer.arrivalMinute);
    serviceType_->setCurrentIndex(serviceType_->findData(static_cast<int>(customer.serviceType)));
    fixedMinutes_->setValue(customer.fixedServiceMinutes.value_or(0));
}

void CustomerInputPage::refreshTable() {
    table_->clearSelection();
    table_->setRowCount(static_cast<int>(customers_.size()));
    for (int row = 0; row < table_->rowCount(); ++row) {
        const auto& customer = customers_[static_cast<std::size_t>(row)];
        const auto type = customer.serviceType == ServiceType::General ? QStringLiteral("一般")
                                                                       : QStringLiteral("特殊");
        const auto duration = customer.fixedServiceMinutes
                                  ? QString::number(*customer.fixedServiceMinutes)
                                  : QStringLiteral("—");
        table_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(customer.name)));
        table_->setItem(row, 1, new QTableWidgetItem(QString::number(customer.arrivalMinute)));
        table_->setItem(row, 2, new QTableWidgetItem(type));
        table_->setItem(row, 3, new QTableWidgetItem(duration));
    }
    emit customersChanged();
}

} // namespace a3
