#pragma once

#include "../model/customer.hpp"

#include <QWidget>

#include <vector>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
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
    int selectedCustomerRow() const;
    void clearForm();
    void loadSelectedCustomer();
    void writeCustomerRow(int row);
    void refreshTable();

    std::vector<Customer> customers_;
    QLineEdit* name_;
    QDoubleSpinBox* arrival_;
    QComboBox* serviceType_;
    QDoubleSpinBox* fixedMinutes_;
    QSpinBox* sampleCount_;
    QTableWidget* table_;
    QLabel* formHint_;
    QPushButton* addButton_;
    QPushButton* updateButton_;
    QPushButton* cancelEditButton_;
};

} // namespace a3
