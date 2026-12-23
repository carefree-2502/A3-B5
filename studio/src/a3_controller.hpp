// 沿 stepSimulation 看一次单步，沿 saveSimulationResult 看一次写库。显示时钟和计算用的事件时刻要分清。
// 实现细节见同目录 a3_controller.cpp。

#pragma once

#include "account/account_store.hpp"
#include "model/customer.hpp"
#include "model/record.hpp"
#include "simulation/bank_simulation.hpp"

#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include <memory>
#include <vector>

namespace studio {

// A3 银行业务模拟工作台控制器：
// 全部业务逻辑、账号鉴权、手写队列/事件链表推进与 SQLite 事务均在 C++17 中执行，
// QML 仅绑定属性与调用槽函数进行声明式渲染。
class A3Controller final : public QObject {
    Q_OBJECT

    // 账号与登录状态
    Q_PROPERTY(bool databaseReady READ databaseReady NOTIFY authChanged)
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY authChanged)
    Q_PROPERTY(QString username READ username NOTIFY authChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY authChanged)
    Q_PROPERTY(QString authNotice READ authNotice NOTIFY authChanged)
    Q_PROPERTY(bool authNoticeIsError READ authNoticeIsError NOTIFY authChanged)

    // 客户录入状态
    Q_PROPERTY(QVariantList customers READ customers NOTIFY customersChanged)
    Q_PROPERTY(int customerCount READ customerCount NOTIFY customersChanged)
    Q_PROPERTY(QString inputNotice READ inputNotice NOTIFY customersChanged)
    Q_PROPERTY(bool inputNoticeIsError READ inputNoticeIsError NOTIFY customersChanged)

    // 实时模拟状态
    Q_PROPERTY(
        QString businessDate READ businessDate WRITE setBusinessDate NOTIFY simulationChanged)
    Q_PROPERTY(int generalWindowCount READ generalWindowCount WRITE setGeneralWindowCount NOTIFY
                   simulationChanged)
    Q_PROPERTY(int specialWindowCount READ specialWindowCount WRITE setSpecialWindowCount NOTIFY
                   simulationChanged)
    Q_PROPERTY(bool simRunning READ simRunning NOTIFY simulationChanged)
    Q_PROPERTY(bool simPaused READ simPaused NOTIFY simulationChanged)
    Q_PROPERTY(bool simFinished READ simFinished NOTIFY simulationChanged)
    Q_PROPERTY(bool hasSimResult READ hasSimResult NOTIFY simulationChanged)
    Q_PROPERTY(int displayMinute READ displayMinute NOTIFY simulationChanged)
    Q_PROPERTY(QString currentTimeText READ currentTimeText NOTIFY simulationChanged)
    Q_PROPERTY(
        int speedMultiplier READ speedMultiplier WRITE setSpeedMultiplier NOTIFY simulationChanged)
    Q_PROPERTY(QString simStatusText READ simStatusText NOTIFY simulationChanged)
    Q_PROPERTY(int servedCount READ servedCount NOTIFY simulationChanged)
    Q_PROPERTY(QVariantList windows READ windows NOTIFY simulationChanged)
    Q_PROPERTY(QVariantList generalQueue READ generalQueue NOTIFY simulationChanged)
    Q_PROPERTY(QVariantList specialQueue READ specialQueue NOTIFY simulationChanged)
    Q_PROPERTY(int simGeneralCount READ simGeneralCount NOTIFY simulationChanged)
    Q_PROPERTY(QString simGeneralAvgStay READ simGeneralAvgStay NOTIFY simulationChanged)
    Q_PROPERTY(int simSpecialCount READ simSpecialCount NOTIFY simulationChanged)
    Q_PROPERTY(QString simSpecialAvgStay READ simSpecialAvgStay NOTIFY simulationChanged)

    // 记录与统计状态
    Q_PROPERTY(QStringList businessDates READ businessDates NOTIFY recordsChanged)
    Q_PROPERTY(QString selectedDate READ selectedDate NOTIFY recordsChanged)
    Q_PROPERTY(QVariantList savedRecordsList READ savedRecordsList NOTIFY recordsChanged)
    Q_PROPERTY(int generalServedCount READ generalServedCount NOTIFY recordsChanged)
    Q_PROPERTY(QString generalAvgStayText READ generalAvgStayText NOTIFY recordsChanged)
    Q_PROPERTY(int specialServedCount READ specialServedCount NOTIFY recordsChanged)
    Q_PROPERTY(QString specialAvgStayText READ specialAvgStayText NOTIFY recordsChanged)
    Q_PROPERTY(int highlightedTicket READ highlightedTicket NOTIFY recordsChanged)
    Q_PROPERTY(QString recordNotice READ recordNotice NOTIFY recordsChanged)
    Q_PROPERTY(bool recordNoticeIsError READ recordNoticeIsError NOTIFY recordsChanged)

public:
    explicit A3Controller(QObject* parent = nullptr, const QString& dbPath = QString(),
                          const QString& connectionName = QStringLiteral("a3_studio_db"));
    ~A3Controller() override = default;

    bool databaseReady() const { return databaseReady_; }
    bool loggedIn() const { return loggedIn_; }
    QString username() const { return profile_.username; }
    QString displayName() const { return profile_.displayName; }
    QString authNotice() const { return authNotice_; }
    bool authNoticeIsError() const { return authNoticeIsError_; }

    QVariantList customers() const;
    int customerCount() const { return static_cast<int>(customers_.size()); }
    QString inputNotice() const { return inputNotice_; }
    bool inputNoticeIsError() const { return inputNoticeIsError_; }

    QString businessDate() const { return businessDate_; }
    Q_INVOKABLE void setBusinessDate(const QString& date);
    int generalWindowCount() const { return generalWindowCount_; }
    Q_INVOKABLE void setGeneralWindowCount(int count);
    int specialWindowCount() const { return specialWindowCount_; }
    Q_INVOKABLE void setSpecialWindowCount(int count);
    bool simRunning() const { return simRunning_; }
    bool simPaused() const { return simPaused_; }
    bool simFinished() const { return simFinished_; }
    bool hasSimResult() const { return hasSimResult_; }
    int displayMinute() const { return displayMinute_; }
    QString currentTimeText() const;
    int speedMultiplier() const { return speedMultiplier_; }
    Q_INVOKABLE void setSpeedMultiplier(int multiplier);
    QString simStatusText() const { return simStatusText_; }
    int servedCount() const;
    QVariantList windows() const;
    QVariantList generalQueue() const;
    QVariantList specialQueue() const;
    int simGeneralCount() const { return simGeneralCount_; }
    QString simGeneralAvgStay() const { return simGeneralAvgStay_; }
    int simSpecialCount() const { return simSpecialCount_; }
    QString simSpecialAvgStay() const { return simSpecialAvgStay_; }

    QStringList businessDates() const { return businessDates_; }
    QString selectedDate() const { return selectedDate_; }
    QVariantList savedRecordsList() const;
    int generalServedCount() const { return generalServedCount_; }
    QString generalAvgStayText() const { return generalAvgStayText_; }
    int specialServedCount() const { return specialServedCount_; }
    QString specialAvgStayText() const { return specialAvgStayText_; }
    int highlightedTicket() const { return highlightedTicket_; }
    QString recordNotice() const { return recordNotice_; }
    bool recordNoticeIsError() const { return recordNoticeIsError_; }

    // 供 C++ 甘特画布读取的实时模拟记录与已保存营业日记录。
    const std::vector<a3::ServiceRecord>& simulationRecords() const;
    const std::vector<a3::ServiceRecord>& savedRecords() const { return savedRecords_; }

    // 账号操作
    Q_INVOKABLE bool registerUser(const QString& username, const QString& password,
                                  const QString& confirmation);
    Q_INVOKABLE bool login(const QString& username, const QString& password);
    Q_INVOKABLE bool updateDisplayName(const QString& newDisplayName);
    Q_INVOKABLE bool changePassword(const QString& currentPassword, const QString& newPassword,
                                    const QString& confirmation);
    Q_INVOKABLE void logout();

    // 客户录入操作
    Q_INVOKABLE bool loadSampleCustomers();
    Q_INVOKABLE bool importCsvFile(const QString& fileUrlOrPath);
    Q_INVOKABLE bool generateRandomCustomers(int count);
    Q_INVOKABLE bool addCustomer(const QString& name, int arrivalMinute, bool isSpecial,
                                 const QString& fixedMinutesText);
    Q_INVOKABLE void removeCustomer(int index);
    Q_INVOKABLE void clearCustomers();

    // 模拟控制操作
    Q_INVOKABLE bool startSimulation();
    Q_INVOKABLE void togglePauseSimulation();
    Q_INVOKABLE bool stepSimulation();
    Q_INVOKABLE bool runToCompletion();
    Q_INVOKABLE void resetSimulation();

    // 记录保存、查询与更正操作
    Q_INVOKABLE int existingRecordCountForSimDate();
    Q_INVOKABLE bool saveSimulationResult();
    Q_INVOKABLE void refreshBusinessDates();
    Q_INVOKABLE void selectDate(const QString& date);
    Q_INVOKABLE bool searchTicket(const QString& ticketText);
    Q_INVOKABLE bool updateRecordItem(int ticketNumber, const QString& name, bool isSpecial,
                                      int arrivalMinute, int startMinute, int endMinute);

    static QString formatMinute(int minute);
    static QString formatTicket(int ticketNumber);

signals:
    void authChanged();
    void customersChanged();
    void simulationChanged();
    void recordsChanged();
    void simCanvasUpdated();
    void savedCanvasUpdated();

private:
    void onSimulationTick();
    a3::SimulationRequest simulationRequest() const;
    QVariantList queueRows(const std::vector<a3::Customer>& customers) const;
    void discardFinishedRun();
    void refreshSimSummary();
    void refreshSavedRecords(const QString& date);
    void updateTimerInterval();
    QString resolveSampleCsvPath() const;

    QSqlDatabase database_;
    std::unique_ptr<a3::AccountStore> accountStore_;
    bool databaseReady_ = false;
    bool loggedIn_ = false;
    a3::AccountProfile profile_;
    QString authNotice_;
    bool authNoticeIsError_ = false;

    std::vector<a3::Customer> customers_;
    QString inputNotice_;
    bool inputNoticeIsError_ = false;

    QString businessDate_;
    int generalWindowCount_ = 3;
    int specialWindowCount_ = 1;
    std::unique_ptr<a3::BankSimulation> simulation_ = std::make_unique<a3::BankSimulation>();
    a3::SimulationResult lastResult_;
    QTimer simTimer_;
    bool simRunning_ = false;
    bool simPaused_ = false;
    bool simFinished_ = false;
    bool hasSimResult_ = false;
    int displayMinute_ = 0;
    int speedMultiplier_ = 2;
    QString simStatusText_;
    int simGeneralCount_ = 0;
    QString simGeneralAvgStay_ = QStringLiteral("—");
    int simSpecialCount_ = 0;
    QString simSpecialAvgStay_ = QStringLiteral("—");

    QStringList businessDates_;
    QString selectedDate_;
    std::vector<a3::ServiceRecord> savedRecords_;
    int generalServedCount_ = 0;
    QString generalAvgStayText_ = QStringLiteral("—");
    int specialServedCount_ = 0;
    QString specialAvgStayText_ = QStringLiteral("—");
    int highlightedTicket_ = -1;
    QString recordNotice_;
    bool recordNoticeIsError_ = false;
};

} // namespace studio
