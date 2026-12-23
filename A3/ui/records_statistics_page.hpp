// 选择日期决定查哪一天，号码决定查哪一行。保存和更正之后都需要重新读记录并更新统计。
// 相关接口：RecordsStatisticsPage、refreshDates、saveSimulationResults。

#pragma once

#include "../model/record.hpp"

#include <QSqlDatabase>
#include <QString>
#include <QWidget>

#include <string>
#include <vector>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

namespace a3 {

// 记录查询、更正与每日统计页面：对接 SQLite 持久层与每日统计计算。
class RecordsStatisticsPage : public QWidget {
    Q_OBJECT

public:
    explicit RecordsStatisticsPage(QSqlDatabase database, QWidget* parent = nullptr);

    // 刷新可选营业日下拉框；preferredDate 非空时优先选中该营业日。
    void refreshDates(const QString& preferredDate = QString());

    // 保存整批模拟结果：先校验与覆盖确认（默认取消），同一事务保存成功后刷新显示。
    bool saveSimulationResults(const std::string& businessDate,
                               const std::vector<ServiceRecord>& records);

private:
    void setupUi();
    void loadSelectedDate();
    void searchByTicket();
    void saveCorrection();
    void populateEditorFromRow(int row);
    void clearEditor();
    void updateStatisticsDisplay(const std::vector<ServiceRecord>& records);

    QSqlDatabase database_;
    std::vector<ServiceRecord> currentRecords_;
    std::string editingBusinessDate_;
    int editingTicketNumber_ = 0;

    QComboBox* dateCombo_ = nullptr;
    QPushButton* refreshButton_ = nullptr;

    QLabel* generalCountLabel_ = nullptr;
    QLabel* generalAvgLabel_ = nullptr;
    QLabel* specialCountLabel_ = nullptr;
    QLabel* specialAvgLabel_ = nullptr;

    QSpinBox* searchTicketSpin_ = nullptr;
    QPushButton* searchButton_ = nullptr;
    QLabel* selectedTicketLabel_ = nullptr;
    QLineEdit* editName_ = nullptr;
    QComboBox* editServiceType_ = nullptr;
    QSpinBox* editArrivalSpin_ = nullptr;
    QSpinBox* editStartSpin_ = nullptr;
    QSpinBox* editEndSpin_ = nullptr;
    QLabel* computedDurationLabel_ = nullptr;
    QPushButton* saveCorrectionButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;

    QTableWidget* recordsTable_ = nullptr;
};

} // namespace a3
