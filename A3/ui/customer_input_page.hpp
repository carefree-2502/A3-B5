#pragma once

#include "../model/customer.hpp"

#include <QWidget>

#include <vector>

class QComboBox;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

namespace a3 {

class CustomerInputPage : public QWidget {
    Q_OBJECT

public:
    explicit CustomerInputPage(QWidget* parent = nullptr);
    const std::vector<Customer>& customers() const;

signals:
    void customersChanged();

private:
    void saveCustomer(bool replaceSelected);
    void importCsv();
    void generateSample();
    void loadSelectedCustomer();
    void refreshTable();

    std::vector<Customer> customers_;
    QLineEdit* name_;
    QSpinBox* arrival_;
    QComboBox* serviceType_;
    QSpinBox* fixedMinutes_;
    QSpinBox* sampleCount_;
    QTableWidget* table_;
    QPushButton* updateButton_;
};

} // namespace a3
