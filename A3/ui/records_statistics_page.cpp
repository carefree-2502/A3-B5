// 选择日期决定查哪一天，号码决定查哪一行。保存和更正之后都需要重新读记录并更新统计。

#include "records_statistics_page.hpp"

#include "../records/customer_records.hpp"
#include "../statistics/daily_statistics.hpp"
#include "member1_style.hpp"

#include <QAbstractItemView>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <utility>

namespace a3 {
namespace {

QString formatTicket(int ticketNumber) {
    return QString::number(ticketNumber).rightJustified(3, QChar('0'));
}

// 表格时间沿用录入和模拟页的 HH:mm 格式。
QString formatMinute(int minutes) {
    const int totalMinutes = 8 * 60 + minutes;
    return QStringLiteral("%1:%2")
        .arg(totalMinutes / 60, 2, 10, QChar('0'))
        .arg(totalMinutes % 60, 2, 10, QChar('0'));
}

QString serviceTypeLabel(ServiceType type) {
    return (type == ServiceType::Special) ? QStringLiteral("特殊业务") : QStringLiteral("一般业务");
}

QString formatAverage(const CategoryStatistics& category) {
    if (!category.averageStayMinutes.has_value()) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1 分钟").arg(*category.averageStayMinutes, 0, 'f', 2);
}

} // namespace

RecordsStatisticsPage::RecordsStatisticsPage(QSqlDatabase database, QWidget* parent)
    : QWidget(parent), database_(std::move(database)) {
    setupUi();
    clearEditor();
    refreshDates();
}

void RecordsStatisticsPage::setupUi() {
    applyMemberPageStyle(*this);
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(memberPageMargins);
    rootLayout->setSpacing(memberPageSpacing);

    // 1. 顶部：营业日选择与刷新
    auto* dateRow = new QHBoxLayout;
    dateCombo_ = new QComboBox(this);
    dateCombo_->setMinimumWidth(160);
    refreshButton_ = new QPushButton(QStringLiteral("刷新"), this);
    dateRow->addWidget(memberPageLabel(QStringLiteral("记录与统计"), "PageTitle"));
    dateRow->addStretch();
    dateRow->addWidget(memberPageLabel(QStringLiteral("营业日"), "Muted"));
    dateRow->addWidget(dateCombo_);
    dateRow->addWidget(refreshButton_);
    rootLayout->addLayout(dateRow);

    // 2. 每日分类统计区
    auto* statsBox = new QGroupBox(QStringLiteral("当日业务统计"), this);
    auto* statsGrid = new QGridLayout(statsBox);
    statsGrid->setContentsMargins(16, 10, 16, 12);
    statsGrid->setHorizontalSpacing(16);
    generalCountLabel_ = new QLabel(QStringLiteral("0 人"), this);
    generalAvgLabel_ = new QLabel(QStringLiteral("—"), this);
    specialCountLabel_ = new QLabel(QStringLiteral("0 人"), this);
    specialAvgLabel_ = new QLabel(QStringLiteral("—"), this);
    statsGrid->addWidget(new QLabel(QStringLiteral("一般业务已办理人数："), this), 0, 0);
    statsGrid->addWidget(generalCountLabel_, 0, 1);
    statsGrid->addWidget(new QLabel(QStringLiteral("一般业务平均逗留时间："), this), 0, 2);
    statsGrid->addWidget(generalAvgLabel_, 0, 3);
    statsGrid->addWidget(new QLabel(QStringLiteral("特殊业务已办理人数："), this), 1, 0);
    statsGrid->addWidget(specialCountLabel_, 1, 1);
    statsGrid->addWidget(new QLabel(QStringLiteral("特殊业务平均逗留时间："), this), 1, 2);
    statsGrid->addWidget(specialAvgLabel_, 1, 3);
    rootLayout->addWidget(statsBox);

    // 3. 按号查询与单条更正区
    auto* editBox = new QGroupBox(QStringLiteral("按号查询与记录更正"), this);
    auto* editBoxLayout = new QVBoxLayout(editBox);
    editBoxLayout->setContentsMargins(16, 10, 16, 12);

    auto* searchRow = new QHBoxLayout;
    searchTicketSpin_ = new QSpinBox(this);
    searchTicketSpin_->setRange(1, 999999);
    searchButton_ = new QPushButton(QStringLiteral("按号查询"), this);
    searchRow->addWidget(new QLabel(QStringLiteral("取号编号："), this));
    searchRow->addWidget(searchTicketSpin_);
    searchRow->addWidget(searchButton_);
    searchRow->addStretch();
    editBoxLayout->addLayout(searchRow);

    auto* formGrid = new QGridLayout;
    selectedTicketLabel_ = new QLabel(QStringLiteral("未选择"), this);
    editName_ = new QLineEdit(this);
    editServiceType_ = new QComboBox(this);
    editServiceType_->addItem(QStringLiteral("一般业务"), static_cast<int>(ServiceType::General));
    editServiceType_->addItem(QStringLiteral("特殊业务"), static_cast<int>(ServiceType::Special));
    editArrivalSpin_ = new QSpinBox(this);
    editArrivalSpin_->setRange(0, 719);
    editArrivalSpin_->setMaximumWidth(110);
    editStartSpin_ = new QSpinBox(this);
    editStartSpin_->setRange(0, 2000);
    editStartSpin_->setMaximumWidth(110);
    editEndSpin_ = new QSpinBox(this);
    editEndSpin_->setRange(0, 2000);
    editEndSpin_->setMaximumWidth(110);
    computedDurationLabel_ = new QLabel(QStringLiteral("0 分钟"), this);
    saveCorrectionButton_ = new QPushButton(QStringLiteral("保存更正"), this);
    saveCorrectionButton_->setObjectName(QStringLiteral("Primary"));

    formGrid->addWidget(new QLabel(QStringLiteral("当前编号："), this), 0, 0);
    formGrid->addWidget(selectedTicketLabel_, 0, 1);
    formGrid->addWidget(new QLabel(QStringLiteral("姓名："), this), 0, 2);
    formGrid->addWidget(editName_, 0, 3);
    formGrid->addWidget(new QLabel(QStringLiteral("业务类型："), this), 0, 4);
    formGrid->addWidget(editServiceType_, 0, 5);
    formGrid->addWidget(new QLabel(QStringLiteral("到达(分)："), this), 1, 0);
    formGrid->addWidget(editArrivalSpin_, 1, 1);
    formGrid->addWidget(new QLabel(QStringLiteral("开始(分)："), this), 1, 2);
    formGrid->addWidget(editStartSpin_, 1, 3);
    formGrid->addWidget(new QLabel(QStringLiteral("结束(分)："), this), 1, 4);
    formGrid->addWidget(editEndSpin_, 1, 5);
    formGrid->addWidget(new QLabel(QStringLiteral("办理时长："), this), 2, 0);
    formGrid->addWidget(computedDurationLabel_, 2, 1);
    formGrid->addWidget(saveCorrectionButton_, 2, 5);
    editBoxLayout->addLayout(formGrid);

    statusLabel_ = memberPageLabel(QString(), "Muted");
    statusLabel_->setWordWrap(true);
    editBoxLayout->addWidget(statusLabel_);
    rootLayout->addWidget(editBox);

    // 4. 底部：当日办理记录明细表
    recordsTable_ = new QTableWidget(0, 8, this);
    recordsTable_->setHorizontalHeaderLabels({
        QStringLiteral("号码"),
        QStringLiteral("姓名"),
        QStringLiteral("业务类型"),
        QStringLiteral("到达"),
        QStringLiteral("开始"),
        QStringLiteral("结束"),
        QStringLiteral("办理时长"),
        QStringLiteral("逗留时间"),
    });
    recordsTable_->verticalHeader()->setVisible(false);
    recordsTable_->verticalHeader()->setDefaultSectionSize(34);
    recordsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    recordsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    recordsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    recordsTable_->setAlternatingRowColors(true);
    recordsTable_->setShowGrid(false);
    recordsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    rootLayout->addWidget(recordsTable_, 1);

    // 连接界面信号与内部槽逻辑
    connect(dateCombo_, &QComboBox::currentIndexChanged, this, [this](int) { loadSelectedDate(); });
    connect(refreshButton_, &QPushButton::clicked, this,
            [this]() { refreshDates(dateCombo_->currentText()); });
    connect(searchButton_, &QPushButton::clicked, this, [this]() { searchByTicket(); });
    connect(saveCorrectionButton_, &QPushButton::clicked, this, [this]() { saveCorrection(); });
    connect(recordsTable_, &QTableWidget::cellClicked, this,
            [this](int row, int) { populateEditorFromRow(row); });

    auto updateDuration = [this]() {
        const int minutes = editEndSpin_->value() - editStartSpin_->value();
        computedDurationLabel_->setText(QStringLiteral("%1 分钟").arg(minutes));
    };
    connect(editStartSpin_, &QSpinBox::valueChanged, this,
            [updateDuration](int) { updateDuration(); });
    connect(editEndSpin_, &QSpinBox::valueChanged, this,
            [updateDuration](int) { updateDuration(); });
}

void RecordsStatisticsPage::refreshDates(const QString& preferredDate) {
    QString err;
    const std::vector<std::string> dates = listBusinessDates(database_, err);
    if (!err.isEmpty()) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("加载营业日失败"), err);
        return;
    }

    const QString trimmedPreferred = preferredDate.trimmed();
    {
        // 批量重建下拉项时屏蔽信号，避免每加一项就触发一次查询。
        const QSignalBlocker blocker(dateCombo_);
        dateCombo_->clear();
        for (const std::string& date : dates) {
            dateCombo_->addItem(QString::fromStdString(date));
        }
        if (!trimmedPreferred.isEmpty()) {
            int idx = dateCombo_->findText(trimmedPreferred);
            if (idx < 0) {
                // 空结果覆盖后当天在库中已无记录，仍应停留在目标日期，避免误跳到其他营业日。
                idx = 0;
                while (idx < dateCombo_->count() && dateCombo_->itemText(idx) > trimmedPreferred) {
                    ++idx;
                }
                dateCombo_->insertItem(idx, trimmedPreferred);
            }
            dateCombo_->setCurrentIndex(idx);
        }
    }

    loadSelectedDate();
}

// 先确定营业日，再取这一天的整批记录。只查询某张票时也不能用一行结果替换全天统计。
void RecordsStatisticsPage::loadSelectedDate() {
    clearEditor();
    recordsTable_->clearSelection();
    recordsTable_->setCurrentCell(-1, -1);
    const QString dateText = dateCombo_->currentText().trimmed();
    if (dateText.isEmpty()) {
        currentRecords_.clear();
        recordsTable_->setRowCount(0);
        updateStatisticsDisplay({});
        statusLabel_->setText(
            QStringLiteral("暂无已保存的营业日记录（可点击表格行或输入编号查询）"));
        return;
    }

    QString err;
    currentRecords_ = listRecordsByDate(database_, dateText.toStdString(), err);
    if (!err.isEmpty()) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("读取记录失败"), err);
        return;
    }

    recordsTable_->setRowCount(static_cast<int>(currentRecords_.size()));
    for (int row = 0; row < static_cast<int>(currentRecords_.size()); ++row) {
        const ServiceRecord& rec = currentRecords_[static_cast<std::size_t>(row)];
        const int stay = rec.endMinute.value_or(0) - rec.arrivalMinute;
        recordsTable_->setItem(row, 0, new QTableWidgetItem(formatTicket(rec.ticketNumber)));
        recordsTable_->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(rec.name)));
        recordsTable_->setItem(row, 2, new QTableWidgetItem(serviceTypeLabel(rec.serviceType)));
        recordsTable_->setItem(row, 3, new QTableWidgetItem(formatMinute(rec.arrivalMinute)));
        recordsTable_->setItem(row, 4, new QTableWidgetItem(formatMinute(*rec.startMinute)));
        recordsTable_->setItem(row, 5, new QTableWidgetItem(formatMinute(*rec.endMinute)));
        recordsTable_->setItem(
            row, 6, new QTableWidgetItem(QStringLiteral("%1 分钟").arg(*rec.serviceMinutes)));
        recordsTable_->setItem(row, 7, new QTableWidgetItem(QStringLiteral("%1 分钟").arg(stay)));
    }

    updateStatisticsDisplay(currentRecords_);
    statusLabel_->setText(QStringLiteral("已加载 %1 的 %2 条记录（点击表格行或按号查询可更正）")
                              .arg(dateText)
                              .arg(currentRecords_.size()));
}

void RecordsStatisticsPage::updateStatisticsDisplay(const std::vector<ServiceRecord>& records) {
    const DailyStatistics stats =
        computeDailyStatistics(records, dateCombo_->currentText().trimmed().toStdString());
    generalCountLabel_->setText(QStringLiteral("%1 人").arg(stats.general.count));
    generalAvgLabel_->setText(formatAverage(stats.general));
    specialCountLabel_->setText(QStringLiteral("%1 人").arg(stats.special.count));
    specialAvgLabel_->setText(formatAverage(stats.special));
}

void RecordsStatisticsPage::searchByTicket() {
    const QString dateText = dateCombo_->currentText().trimmed();
    if (dateText.isEmpty()) {
        showMemberMessage(this, QMessageBox::Information, QStringLiteral("提示"),
                          QStringLiteral("当前没有可查询的营业日"));
        return;
    }

    const int ticket = searchTicketSpin_->value();
    QString err;
    const auto found = findRecord(database_, dateText.toStdString(), ticket, err);
    if (!err.isEmpty()) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("查询失败"), err);
        return;
    }
    if (!found.has_value()) {
        clearEditor();
        statusLabel_->setText(
            QStringLiteral("未在 %1 找到取号编号 %2 的记录").arg(dateText, formatTicket(ticket)));
        return;
    }

    for (int row = 0; row < static_cast<int>(currentRecords_.size()); ++row) {
        if (currentRecords_[static_cast<std::size_t>(row)].ticketNumber == ticket) {
            recordsTable_->selectRow(row);
            populateEditorFromRow(row);
            statusLabel_->setText(
                QStringLiteral("已定位到编号 %1，可在上方修改后保存").arg(formatTicket(ticket)));
            return;
        }
    }
}

void RecordsStatisticsPage::populateEditorFromRow(int row) {
    if (row < 0 || row >= static_cast<int>(currentRecords_.size())) {
        return;
    }
    const ServiceRecord& rec = currentRecords_[static_cast<std::size_t>(row)];
    editingBusinessDate_ = rec.businessDate;
    editingTicketNumber_ = rec.ticketNumber;

    selectedTicketLabel_->setText(QStringLiteral("%1 (%2)").arg(
        formatTicket(rec.ticketNumber), QString::fromStdString(rec.businessDate)));
    editName_->setText(QString::fromStdString(rec.name));
    const int typeIndex = editServiceType_->findData(static_cast<int>(rec.serviceType));
    if (typeIndex >= 0) {
        editServiceType_->setCurrentIndex(typeIndex);
    }
    editArrivalSpin_->setValue(rec.arrivalMinute);
    editStartSpin_->setValue(rec.startMinute.value_or(0));
    editEndSpin_->setValue(rec.endMinute.value_or(0));
    computedDurationLabel_->setText(
        QStringLiteral("%1 分钟").arg(editEndSpin_->value() - editStartSpin_->value()));

    editName_->setEnabled(true);
    editServiceType_->setEnabled(true);
    editArrivalSpin_->setEnabled(true);
    editStartSpin_->setEnabled(true);
    editEndSpin_->setEnabled(true);
    saveCorrectionButton_->setEnabled(true);
}

void RecordsStatisticsPage::clearEditor() {
    editingBusinessDate_.clear();
    editingTicketNumber_ = 0;
    selectedTicketLabel_->setText(QStringLiteral("未选择"));
    editName_->clear();
    editArrivalSpin_->setValue(0);
    editStartSpin_->setValue(0);
    editEndSpin_->setValue(0);
    computedDurationLabel_->setText(QStringLiteral("0 分钟"));

    editName_->setEnabled(false);
    editServiceType_->setEnabled(false);
    editArrivalSpin_->setEnabled(false);
    editStartSpin_->setEnabled(false);
    editEndSpin_->setEnabled(false);
    saveCorrectionButton_->setEnabled(false);
}

// 保留原来的日期和号码，读取可修改字段。提交失败时不能把表格改成数据库中不存在的值。
void RecordsStatisticsPage::saveCorrection() {
    if (editingTicketNumber_ <= 0 || editingBusinessDate_.empty()) {
        showMemberMessage(this, QMessageBox::Information, QStringLiteral("提示"),
                          QStringLiteral("请先查询或点击表格中的一条记录"));
        return;
    }

    ServiceRecord updated;
    updated.businessDate = editingBusinessDate_;
    updated.ticketNumber = editingTicketNumber_;
    updated.name = editName_->text().trimmed().toStdString();
    updated.serviceType = static_cast<ServiceType>(editServiceType_->currentData().toInt());
    updated.arrivalMinute = editArrivalSpin_->value();
    updated.startMinute = editStartSpin_->value();
    updated.endMinute = editEndSpin_->value();
    updated.serviceMinutes = editEndSpin_->value() - editStartSpin_->value();

    const int savedTicket = editingTicketNumber_;
    QString err;
    if (!updateRecord(database_, editingBusinessDate_, editingTicketNumber_, updated, err)) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("更正失败"), err);
        return;
    }

    loadSelectedDate();
    statusLabel_->setText(
        QStringLiteral("编号 %1 更正成功，统计已刷新").arg(formatTicket(savedTicket)));
}

// 用户取消覆盖就不进入写事务。真正写入仍经过 records 模块，与工作台共用失败回滚逻辑。
bool RecordsStatisticsPage::saveSimulationResults(const std::string& businessDate,
                                                  const std::vector<ServiceRecord>& records) {
    QString err;
    if (!validateRecordBatch(records, businessDate, err)) {
        showMemberMessage(this, QMessageBox::Warning, QStringLiteral("无法保存模拟结果"), err);
        return false;
    }

    const auto existingCount = countRecordsByDate(database_, businessDate, err);
    if (!existingCount.has_value()) {
        showMemberMessage(this, QMessageBox::Critical, QStringLiteral("读取数据库失败"), err);
        return false;
    }

    // 已有旧记录时弹出确认框，并按要求默认选中「取消」。
    if (*existingCount > 0) {
        const bool confirm = showMemberMessage(
            this, QMessageBox::Warning, QStringLiteral("确认覆盖"),
            QStringLiteral("将覆盖当天已有 %1 条记录，是否继续？").arg(*existingCount),
            QStringLiteral("覆盖保存"));
        if (!confirm) {
            statusLabel_->setText(QStringLiteral("已取消覆盖保存，数据库原记录不变"));
            return false;
        }
    }

    if (!replaceRecordsForDate(database_, businessDate, records, err)) {
        showMemberMessage(
            this, QMessageBox::Critical, QStringLiteral("保存失败"),
            QStringLiteral("保存模拟记录失败，已回滚并保留原记录：\n%1").arg(err));
        return false;
    }

    refreshDates(QString::fromStdString(businessDate));
    statusLabel_->setText(QStringLiteral("已保存 %1 的 %2 条记录")
                              .arg(QString::fromStdString(businessDate))
                              .arg(records.size()));
    return true;
}

} // namespace a3
