// 这里连接 A3View 和银行核心。读入名单后先准备事件，再按时刻推进，最后由用户选择是否保存。

#include "a3_controller.hpp"

#include "input/customer_input.hpp"
#include "records/customer_records.hpp"
#include "records/database.hpp"
#include "statistics/daily_statistics.hpp"

#include "input_path.hpp"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

namespace studio {
namespace {

QString formatAverageStay(const a3::CategoryStatistics& stats) {
    if (!stats.averageStayMinutes.has_value()) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1 分钟").arg(*stats.averageStayMinutes, 0, 'f', 2);
}

QVariantMap recordToVariant(const a3::ServiceRecord& rec) {
    QVariantMap item;
    item.insert(QStringLiteral("businessDate"), QString::fromStdString(rec.businessDate));
    item.insert(QStringLiteral("ticketNumber"), rec.ticketNumber);
    item.insert(QStringLiteral("ticketText"), A3Controller::formatTicket(rec.ticketNumber));
    item.insert(QStringLiteral("name"), QString::fromStdString(rec.name));
    item.insert(QStringLiteral("isSpecial"), rec.serviceType == a3::ServiceType::Special);
    item.insert(QStringLiteral("serviceTypeText"), rec.serviceType == a3::ServiceType::Special
                                                       ? QStringLiteral("特殊业务")
                                                       : QStringLiteral("一般业务"));
    item.insert(QStringLiteral("arrivalMinute"), rec.arrivalMinute);
    item.insert(QStringLiteral("arrivalText"), A3Controller::formatMinute(rec.arrivalMinute));
    item.insert(QStringLiteral("startMinute"), rec.startMinute.value_or(-1));
    item.insert(QStringLiteral("startText"), rec.startMinute
                                                 ? A3Controller::formatMinute(*rec.startMinute)
                                                 : QStringLiteral("—"));
    item.insert(QStringLiteral("endMinute"), rec.endMinute.value_or(-1));
    item.insert(QStringLiteral("endText"),
                rec.endMinute ? A3Controller::formatMinute(*rec.endMinute) : QStringLiteral("—"));
    item.insert(QStringLiteral("serviceMinutes"), rec.serviceMinutes.value_or(-1));
    item.insert(QStringLiteral("serviceText"),
                rec.serviceMinutes ? QStringLiteral("%1 分钟").arg(*rec.serviceMinutes)
                                   : QStringLiteral("—"));
    const int waitMinutes = rec.startMinute ? (*rec.startMinute - rec.arrivalMinute) : -1;
    const int stayMinutes = rec.endMinute ? (*rec.endMinute - rec.arrivalMinute) : -1;
    item.insert(QStringLiteral("waitText"), waitMinutes >= 0
                                                ? QStringLiteral("%1 分钟").arg(waitMinutes)
                                                : QStringLiteral("—"));
    item.insert(QStringLiteral("stayText"), stayMinutes >= 0
                                                ? QStringLiteral("%1 分钟").arg(stayMinutes)
                                                : QStringLiteral("—"));
    return item;
}

} // namespace

A3Controller::A3Controller(QObject* parent, const QString& dbPath, const QString& connectionName)
    : QObject(parent), businessDate_(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"))),
      simStatusText_(
          QStringLiteral("就绪：录入或导入客户后，点击「开始模拟」观察排队与柜台办理。")) {
    QString dbError;
    database_ = a3::openAppDatabase(dbError, dbPath, connectionName);
    if (!database_.isOpen()) {
        authNotice_ = QStringLiteral("数据库打开失败：%1").arg(dbError);
        authNoticeIsError_ = true;
    } else {
        accountStore_ = std::make_unique<a3::AccountStore>(database_);
        QString initError;
        if (!accountStore_->initialize(initError)) {
            authNotice_ = QStringLiteral("账号表初始化失败：%1").arg(initError);
            authNoticeIsError_ = true;
        } else {
            databaseReady_ = true;
            authNotice_ = QStringLiteral("请登录，首次使用可先注册。");
            authNoticeIsError_ = false;
        }
    }

    connect(&simTimer_, &QTimer::timeout, this, &A3Controller::onSimulationTick);
    updateTimerInterval();

    // 默认预载固定样例，方便演示时快速体验。
    loadSampleCustomers();
    if (databaseReady_) {
        refreshBusinessDates();
    }
}

QString A3Controller::formatMinute(int minute) {
    const int totalMinutes = a3::SimulationConfig::openingHour * 60 + minute;
    const int hours = totalMinutes / 60;
    const int mins = totalMinutes % 60;
    return QStringLiteral("%1:%2")
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(mins, 2, 10, QLatin1Char('0'));
}

QString A3Controller::formatTicket(int ticketNumber) {
    if (ticketNumber <= 0) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1").arg(ticketNumber, 3, 10, QLatin1Char('0'));
}

QVariantList A3Controller::customers() const {
    QVariantList list;
    list.reserve(static_cast<int>(customers_.size()));
    for (std::size_t i = 0; i < customers_.size(); ++i) {
        const a3::Customer& customer = customers_[i];
        QVariantMap map;
        map.insert(QStringLiteral("index"), static_cast<int>(i));
        map.insert(QStringLiteral("name"), QString::fromStdString(customer.name));
        map.insert(QStringLiteral("arrivalMinute"), customer.arrivalMinute);
        map.insert(QStringLiteral("arrivalText"), formatMinute(customer.arrivalMinute));
        map.insert(QStringLiteral("isSpecial"), customer.serviceType == a3::ServiceType::Special);
        map.insert(QStringLiteral("serviceTypeText"),
                   customer.serviceType == a3::ServiceType::Special ? QStringLiteral("特殊业务")
                                                                    : QStringLiteral("一般业务"));
        map.insert(QStringLiteral("hasFixed"), customer.fixedServiceMinutes.has_value());
        map.insert(QStringLiteral("fixedText"),
                   customer.fixedServiceMinutes
                       ? QStringLiteral("%1 分钟").arg(*customer.fixedServiceMinutes)
                       : QStringLiteral("随机"));
        list.append(map);
    }
    return list;
}

void A3Controller::setBusinessDate(const QString& date) {
    if (simRunning_ || businessDate_ == date) {
        return;
    }
    businessDate_ = date.trimmed();
    discardFinishedRun();
    emit simulationChanged();
}

void A3Controller::setGeneralWindowCount(int count) {
    if (simRunning_) {
        return;
    }
    const int clamped = std::clamp(count, 0, 12);
    if (generalWindowCount_ == clamped) {
        return;
    }
    generalWindowCount_ = clamped;
    discardFinishedRun();
    emit simulationChanged();
}

void A3Controller::setSpecialWindowCount(int count) {
    if (simRunning_) {
        return;
    }
    const int clamped = std::clamp(count, 1, 12);
    if (specialWindowCount_ == clamped) {
        return;
    }
    specialWindowCount_ = clamped;
    discardFinishedRun();
    emit simulationChanged();
}

QString A3Controller::currentTimeText() const {
    return formatMinute(displayMinute_);
}

void A3Controller::setSpeedMultiplier(int multiplier) {
    const int clamped = std::clamp(multiplier, 1, 8);
    if (speedMultiplier_ == clamped) {
        return;
    }
    speedMultiplier_ = clamped;
    updateTimerInterval();
    emit simulationChanged();
}

void A3Controller::updateTimerInterval() {
    // 1x 约 640 ms/分钟，8x 约 80 ms/分钟，保证动画清晰又不拖沓。
    simTimer_.setInterval(std::max(60, 640 / speedMultiplier_));
}

int A3Controller::servedCount() const {
    int count = 0;
    for (const a3::ServiceRecord& rec : simulationRecords()) {
        if (rec.endMinute.has_value()) {
            ++count;
        }
    }
    return count;
}

// 窗口可能还没开始接客。开跑前用配置生成空窗，开始后从模拟器读每个窗口当前正在服务的人。
QVariantList A3Controller::windows() const {
    QVariantList list;
    if (simulation_->prepared()) {
        for (const a3::Window& w : simulation_->windows()) {
            QVariantMap map;
            map.insert(QStringLiteral("number"), w.number);
            map.insert(QStringLiteral("isSpecial"), w.type == a3::WindowType::Special);
            map.insert(QStringLiteral("typeText"), w.type == a3::WindowType::Special
                                                       ? QStringLiteral("特殊窗口")
                                                       : QStringLiteral("一般窗口"));
            map.insert(QStringLiteral("busy"), w.isBusy());
            if (w.currentCustomer.has_value()) {
                const a3::Customer& c = *w.currentCustomer;
                const auto startOpt = simulation_->windowStartMinute(w.number);
                const int startMin = startOpt.value_or(displayMinute_);
                const int elapsed = std::max(0, displayMinute_ - startMin);
                map.insert(QStringLiteral("ticketText"), formatTicket(c.ticketNumber));
                map.insert(QStringLiteral("customerName"), QString::fromStdString(c.name));
                map.insert(QStringLiteral("customerIsSpecial"),
                           c.serviceType == a3::ServiceType::Special);
                map.insert(QStringLiteral("startText"), formatMinute(startMin));
                map.insert(QStringLiteral("elapsedText"),
                           QStringLiteral("已办理 %1 分钟").arg(elapsed));
                double progress = 0.35;
                if (c.fixedServiceMinutes.has_value() && *c.fixedServiceMinutes > 0) {
                    progress = std::clamp(static_cast<double>(elapsed) /
                                              static_cast<double>(*c.fixedServiceMinutes),
                                          0.08, 1.0);
                }
                map.insert(QStringLiteral("progress"), progress);
            } else {
                map.insert(QStringLiteral("ticketText"), QStringLiteral("空闲"));
                map.insert(QStringLiteral("customerName"), QStringLiteral("等待叫号"));
                map.insert(QStringLiteral("customerIsSpecial"), false);
                map.insert(QStringLiteral("startText"), QStringLiteral("—"));
                map.insert(QStringLiteral("elapsedText"), QStringLiteral("窗口可用"));
                map.insert(QStringLiteral("progress"), 0.0);
            }
            list.append(map);
        }
        return list;
    }

    // 尚未启动模拟时按当前窗口数量配置展示预览卡片。
    int number = 1;
    for (int i = 0; i < generalWindowCount_; ++i, ++number) {
        QVariantMap map;
        map.insert(QStringLiteral("number"), number);
        map.insert(QStringLiteral("isSpecial"), false);
        map.insert(QStringLiteral("typeText"), QStringLiteral("一般窗口"));
        map.insert(QStringLiteral("busy"), false);
        map.insert(QStringLiteral("ticketText"), QStringLiteral("待命"));
        map.insert(QStringLiteral("customerName"), QStringLiteral("尚未开办"));
        map.insert(QStringLiteral("customerIsSpecial"), false);
        map.insert(QStringLiteral("startText"), QStringLiteral("—"));
        map.insert(QStringLiteral("elapsedText"), QStringLiteral("08:00 开门"));
        map.insert(QStringLiteral("progress"), 0.0);
        list.append(map);
    }
    for (int i = 0; i < specialWindowCount_; ++i, ++number) {
        QVariantMap map;
        map.insert(QStringLiteral("number"), number);
        map.insert(QStringLiteral("isSpecial"), true);
        map.insert(QStringLiteral("typeText"), QStringLiteral("特殊窗口"));
        map.insert(QStringLiteral("busy"), false);
        map.insert(QStringLiteral("ticketText"), QStringLiteral("待命"));
        map.insert(QStringLiteral("customerName"), QStringLiteral("尚未开办"));
        map.insert(QStringLiteral("customerIsSpecial"), false);
        map.insert(QStringLiteral("startText"), QStringLiteral("—"));
        map.insert(QStringLiteral("elapsedText"), QStringLiteral("优先特殊 · 兼办一般"));
        map.insert(QStringLiteral("progress"), 0.0);
        list.append(map);
    }
    return list;
}

// 画面需要从队首看到队尾，只读队列副本。取走一个节点会改变下一次叫号结果，不能用于刷新。
QVariantList A3Controller::queueRows(const std::vector<a3::Customer>& customers) const {
    QVariantList list;
    for (const auto& customer : customers) {
        QVariantMap map;
        map.insert(QStringLiteral("ticketText"), formatTicket(customer.ticketNumber));
        map.insert(QStringLiteral("name"), QString::fromStdString(customer.name));
        map.insert(QStringLiteral("arrivalText"), formatMinute(customer.arrivalMinute));
        list.append(map);
    }
    return list;
}

QVariantList A3Controller::generalQueue() const {
    return simulation_->prepared() ? queueRows(simulation_->waitingQueue().generalCustomers())
                                   : QVariantList{};
}

QVariantList A3Controller::specialQueue() const {
    return simulation_->prepared() ? queueRows(simulation_->waitingQueue().specialCustomers())
                                   : QVariantList{};
}

// 运行中按办结顺序追加。最终结果按号码排序，便于和保存后的记录逐行核对。
const std::vector<a3::ServiceRecord>& A3Controller::simulationRecords() const {
    if (hasSimResult_) {
        return lastResult_.records;
    }
    return simulation_->records();
}

QVariantList A3Controller::savedRecordsList() const {
    QVariantList list;
    list.reserve(static_cast<int>(savedRecords_.size()));
    for (const a3::ServiceRecord& rec : savedRecords_) {
        list.append(recordToVariant(rec));
    }
    return list;
}

// 注册只负责创建账号。等用户再登录成功，才让页面显示营业厅和个人资料。
bool A3Controller::registerUser(const QString& username, const QString& password,
                                const QString& confirmation) {
    if (!databaseReady_ || !accountStore_) {
        authNotice_ = QStringLiteral("数据库尚未就绪，无法注册。");
        authNoticeIsError_ = true;
        emit authChanged();
        return false;
    }
    QString error;
    if (!accountStore_->registerAccount(username, password, confirmation, error)) {
        authNotice_ = error;
        authNoticeIsError_ = true;
        emit authChanged();
        return false;
    }
    authNotice_ = QStringLiteral("账号「%1」注册成功，请直接登录。").arg(username.trimmed());
    authNoticeIsError_ = false;
    emit authChanged();
    return true;
}

bool A3Controller::login(const QString& username, const QString& password) {
    if (!databaseReady_ || !accountStore_) {
        authNotice_ = QStringLiteral("数据库尚未就绪，无法登录。");
        authNoticeIsError_ = true;
        emit authChanged();
        return false;
    }
    QString error;
    a3::AccountProfile loggedProfile;
    if (!accountStore_->login(username, password, loggedProfile, error)) {
        authNotice_ = error;
        authNoticeIsError_ = true;
        emit authChanged();
        return false;
    }
    profile_ = loggedProfile;
    loggedIn_ = true;
    authNotice_ = QStringLiteral("欢迎回来，%1").arg(profile_.displayName);
    authNoticeIsError_ = false;
    refreshBusinessDates();
    emit authChanged();
    return true;
}

bool A3Controller::updateDisplayName(const QString& newDisplayName) {
    if (!loggedIn_ || !accountStore_) {
        return false;
    }
    QString error;
    if (!accountStore_->updateDisplayName(profile_, newDisplayName, error)) {
        authNotice_ = error;
        authNoticeIsError_ = true;
        emit authChanged();
        return false;
    }
    authNotice_ = QStringLiteral("显示名称已更新为「%1」。").arg(profile_.displayName);
    authNoticeIsError_ = false;
    emit authChanged();
    return true;
}

bool A3Controller::changePassword(const QString& currentPassword, const QString& newPassword,
                                  const QString& confirmation) {
    if (!loggedIn_ || !accountStore_) {
        return false;
    }
    QString error;
    if (!accountStore_->changePassword(profile_.username, currentPassword, newPassword,
                                       confirmation, error)) {
        authNotice_ = error;
        authNoticeIsError_ = true;
        emit authChanged();
        return false;
    }
    authNotice_ = QStringLiteral("密码已更新，已重新生成独立随机盐。");
    authNoticeIsError_ = false;
    emit authChanged();
    return true;
}

void A3Controller::logout() {
    if (simRunning_) {
        resetSimulation();
    }
    loggedIn_ = false;
    profile_ = a3::AccountProfile{};
    authNotice_ = QStringLiteral("已安全退出当前账号。");
    authNoticeIsError_ = false;
    emit authChanged();
}

QString A3Controller::resolveSampleCsvPath() const {
    return samplePath(QStringLiteral("A3"), QStringLiteral("customers.csv"));
}

bool A3Controller::loadSampleCustomers() {
    const QString path = resolveSampleCsvPath();
    if (path.isEmpty()) {
        inputNotice_ = QStringLiteral("未找到样例文件 A3/data/customers.csv。");
        inputNoticeIsError_ = true;
        emit customersChanged();
        return false;
    }
    return importCsvFile(path);
}

// 从文件对话框得到路径，转为输入流交给纯 C++ 解析。文件读不出和内容错误分别给出提示。
bool A3Controller::importCsvFile(const QString& fileUrlOrPath) {
    const QString localPath = localPathFromInput(fileUrlOrPath);
    std::ifstream file(std::filesystem::u8path(localPath.toStdString()));
    if (!file.is_open()) {
        inputNotice_ = QStringLiteral("无法打开 CSV 文件：%1").arg(localPath);
        inputNoticeIsError_ = true;
        emit customersChanged();
        return false;
    }
    // 实际显示的名单在控制器里。读取失败时只更新错误提示并返回，成功才替换名单。
    // 换了输入，已经完成的旧模拟也要作废，否则新名单上会挂着旧统计。
    std::vector<a3::Customer> imported;
    std::string error;
    if (!a3::importCustomersCsv(file, imported, error)) {
        inputNotice_ = QString::fromStdString(error);
        inputNoticeIsError_ = true;
        emit customersChanged();
        return false;
    }
    customers_ = std::move(imported);
    discardFinishedRun();
    inputNotice_ = QStringLiteral("已导入 %1 位客户（%2）。")
                       .arg(customers_.size())
                       .arg(QFileInfo(localPath).fileName());
    inputNoticeIsError_ = false;
    emit customersChanged();
    return true;
}

bool A3Controller::generateRandomCustomers(int count) {
    std::vector<a3::Customer> generated;
    std::string error;
    if (!a3::generateCustomers(count, generated, error)) {
        inputNotice_ = QString::fromStdString(error);
        inputNoticeIsError_ = true;
        emit customersChanged();
        return false;
    }
    customers_ = std::move(generated);
    discardFinishedRun();
    inputNotice_ =
        QStringLiteral("已随机生成 %1 位客户（到达时间 08:00–19:59）。").arg(customers_.size());
    inputNoticeIsError_ = false;
    emit customersChanged();
    return true;
}

// 表单里时长可以留空，所以先按字符串读取。只有真的填了数字才设置可选时长。
bool A3Controller::addCustomer(const QString& name, int arrivalMinute, bool isSpecial,
                               const QString& fixedMinutesText) {
    a3::Customer customer;
    customer.name = name.trimmed().toStdString();
    customer.arrivalMinute = arrivalMinute;
    customer.serviceType = isSpecial ? a3::ServiceType::Special : a3::ServiceType::General;

    const QString trimmedFixed = fixedMinutesText.trimmed();
    if (!trimmedFixed.isEmpty()) {
        bool ok = false;
        const int minutes = trimmedFixed.toInt(&ok);
        if (!ok) {
            inputNotice_ = QStringLiteral("指定办理时长须为整数，或留空表示随机生成。");
            inputNoticeIsError_ = true;
            emit customersChanged();
            return false;
        }
        customer.fixedServiceMinutes = minutes;
    }

    // 手工输入也先过统一的客户校验。错误直接留在表单里，不会多出一名不合格的客户。
    std::string error;
    if (!a3::validateCustomer(customer, error)) {
        inputNotice_ = QString::fromStdString(error);
        inputNoticeIsError_ = true;
        emit customersChanged();
        return false;
    }
    customers_.push_back(std::move(customer));
    discardFinishedRun();
    inputNotice_ = QStringLiteral("已添加客户「%1」，当前共 %2 位。")
                       .arg(name.trimmed())
                       .arg(customers_.size());
    inputNoticeIsError_ = false;
    emit customersChanged();
    return true;
}

// 删除前先检查行号是否落在名单里。删除一个人后，后面的人依次往前挪，原来的行号可能已经换人。
// 若要批量删，不能用失效的迭代器继续往后走。当前代码每次只删除选中的一行。
void A3Controller::removeCustomer(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= customers_.size()) {
        return;
    }
    customers_.erase(customers_.begin() + index);
    discardFinishedRun();
    inputNotice_ = QStringLiteral("已移除所选客户，当前剩余 %1 位。").arg(customers_.size());
    inputNoticeIsError_ = false;
    emit customersChanged();
}

void A3Controller::clearCustomers() {
    customers_.clear();
    discardFinishedRun();
    inputNotice_ = QStringLiteral("已清空当前客户列表。");
    inputNoticeIsError_ = false;
    emit customersChanged();
}

// 动画、单步和一键完成都从这里读取同一组参数，区别只是何时调用 step。
a3::SimulationRequest A3Controller::simulationRequest() const {
    a3::SimulationRequest request;
    request.businessDate = businessDate_.toStdString();
    request.customers = customers_;
    request.config.generalWindowCount = generalWindowCount_;
    request.config.specialWindowCount = specialWindowCount_;
    return request;
}

bool A3Controller::startSimulation() {
    simTimer_.stop();

    std::string error;
    if (!simulation_->prepare(simulationRequest(), error)) {
        simStatusText_ = QStringLiteral("无法启动模拟：%1").arg(QString::fromStdString(error));
        simRunning_ = false;
        simPaused_ = false;
        simFinished_ = false;
        hasSimResult_ = false;
        emit simulationChanged();
        emit simCanvasUpdated();
        return false;
    }

    displayMinute_ = 0;
    hasSimResult_ = false;
    lastResult_ = a3::SimulationResult{};

    if (simulation_->finished()) {
        // 空客户列表按规格直接结束。
        simRunning_ = false;
        simPaused_ = false;
        simFinished_ = true;
        hasSimResult_ = true;
        lastResult_ = simulation_->result();
        simStatusText_ = QStringLiteral("客户列表为空，模拟直接结束（0 人办理）。");
        refreshSimSummary();
        emit simulationChanged();
        emit simCanvasUpdated();
        return true;
    }

    simRunning_ = true;
    simPaused_ = false;
    simFinished_ = false;
    simStatusText_ = QStringLiteral("模拟中。同一分钟先办结，再入队，最后叫号。");

    // 若 08:00 就有事件，立即处理第 0 分钟让界面马上呈现开场变化。
    const auto firstEvent = simulation_->nextEventMinute();
    if (firstEvent.has_value() && *firstEvent == 0) {
        std::string stepError;
        if (!simulation_->step(stepError)) {
            simStatusText_ = QStringLiteral("模拟异常：%1").arg(QString::fromStdString(stepError));
            simRunning_ = false;
            emit simulationChanged();
            return false;
        }
        displayMinute_ = simulation_->currentMinute();
        if (simulation_->finished()) {
            simRunning_ = false;
            simFinished_ = true;
            hasSimResult_ = true;
            lastResult_ = simulation_->result();
            simStatusText_ = QStringLiteral("模拟已完成，共办理 %1 位客户，可点击「保存结果」。")
                                 .arg(lastResult_.records.size());
        }
    }

    refreshSimSummary();
    if (simRunning_) {
        updateTimerInterval();
        simTimer_.start();
    }
    emit simulationChanged();
    emit simCanvasUpdated();
    return true;
}

void A3Controller::togglePauseSimulation() {
    if (!simRunning_) {
        return;
    }
    if (simPaused_) {
        simPaused_ = false;
        simTimer_.start();
        simStatusText_ = QStringLiteral("模拟已继续（%1x 倍速）。").arg(speedMultiplier_);
    } else {
        simPaused_ = true;
        simTimer_.stop();
        simStatusText_ = QStringLiteral("模拟已暂停，可点击「单步」观察下一个事件时间点。");
    }
    emit simulationChanged();
}

// 第一次点单步要先建一轮新模拟。样例第一个事件就在开门时，所以启动后立刻暂停在 08:00。
// 以后每点一次处理下一个事件时刻。08:01 的两个人同一步入队，按钮不需要点两次。
bool A3Controller::stepSimulation() {
    if (!simulation_->prepared() || simulation_->finished()) {
        if (!simRunning_ && !simFinished_) {
            if (!startSimulation()) {
                return false;
            }
            if (simRunning_) {
                simPaused_ = true;
                simTimer_.stop();
                simStatusText_ =
                    QStringLiteral("已进入单步模式，当前时间 %1。").arg(currentTimeText());
                emit simulationChanged();
            }
            return true;
        }
        return false;
    }

    // 单步前先停住自动播放。调用核心后直接读取它刚处理完的时刻，因此一次点击可能跨过好几分钟。
    simTimer_.stop();
    simPaused_ = true;
    std::string error;
    if (!simulation_->step(error)) {
        simStatusText_ = QStringLiteral("单步推进失败：%1").arg(QString::fromStdString(error));
        simRunning_ = false;
        emit simulationChanged();
        return false;
    }
    displayMinute_ = simulation_->currentMinute();
    if (simulation_->finished()) {
        simRunning_ = false;
        simPaused_ = false;
        simFinished_ = true;
        hasSimResult_ = true;
        lastResult_ = simulation_->result();
        simStatusText_ = QStringLiteral("模拟已完成，共办理 %1 位客户，可点击「保存结果」。")
                             .arg(lastResult_.records.size());
    } else {
        simStatusText_ = QStringLiteral("已推进到 %1（已办结 %2/%3 位）。")
                             .arg(currentTimeText())
                             .arg(servedCount())
                             .arg(customers_.size());
    }
    refreshSimSummary();
    emit simulationChanged();
    emit simCanvasUpdated();
    return true;
}

// 已经单步到一半时要接着跑，不能再 prepare 一次，否则之前的等待和随机时长都会丢失。
bool A3Controller::runToCompletion() {
    if (!simulation_->prepared() || simFinished_) {
        std::string error;
        if (!simulation_->prepare(simulationRequest(), error)) {
            simStatusText_ = QStringLiteral("无法运行模拟：%1").arg(QString::fromStdString(error));
            emit simulationChanged();
            return false;
        }
    }

    simTimer_.stop();
    std::string error;
    while (!simulation_->finished()) {
        if (!simulation_->step(error)) {
            simStatusText_ = QStringLiteral("模拟中断：%1").arg(QString::fromStdString(error));
            simRunning_ = false;
            simPaused_ = false;
            emit simulationChanged();
            return false;
        }
    }

    displayMinute_ = simulation_->currentMinute();
    simRunning_ = false;
    simPaused_ = false;
    simFinished_ = true;
    hasSimResult_ = true;
    lastResult_ = simulation_->result();
    simStatusText_ = QStringLiteral("模拟已完成（共 %1 位客户），可点击「保存结果」。")
                         .arg(lastResult_.records.size());
    refreshSimSummary();
    emit simulationChanged();
    emit simCanvasUpdated();
    return true;
}

// 改了名单或配置后，旧结果不再对应屏幕上的输入。已入库的记录不受影响。
void A3Controller::discardFinishedRun() {
    if (simFinished_ || hasSimResult_) {
        resetSimulation();
    }
}

void A3Controller::resetSimulation() {
    simTimer_.stop();
    simulation_ = std::make_unique<a3::BankSimulation>();
    simRunning_ = false;
    simPaused_ = false;
    simFinished_ = false;
    hasSimResult_ = false;
    displayMinute_ = 0;
    lastResult_ = a3::SimulationResult{};
    simGeneralCount_ = 0;
    simGeneralAvgStay_ = QStringLiteral("—");
    simSpecialCount_ = 0;
    simSpecialAvgStay_ = QStringLiteral("—");
    simStatusText_ = QStringLiteral("已重置：可调整营业日或窗口数量后重新开始模拟。");
    emit simulationChanged();
    emit simCanvasUpdated();
}

// 定时器负责让显示时钟走动，下一事件尚未到达时不改变队伍。真正取事件的仍是核心的 step。
void A3Controller::onSimulationTick() {
    if (!simRunning_ || simPaused_ || simulation_->finished()) {
        simTimer_.stop();
        return;
    }

    const auto nextEvent = simulation_->nextEventMinute();
    if (!nextEvent.has_value()) {
        simTimer_.stop();
        simRunning_ = false;
        simFinished_ = true;
        hasSimResult_ = true;
        lastResult_ = simulation_->result();
        refreshSimSummary();
        emit simulationChanged();
        emit simCanvasUpdated();
        return;
    }

    // 两个事件间隔过大时自动快进，既保留逐分钟动画又不会在空档分钟卡顿。
    // 屏幕时间可以一分一分向前走，到了没有业务变化的空档还能快进。
    // 这条提前返回的路只刷新显示。真正的窗口和队伍变化仍由下面的 step 处理。
    if (displayMinute_ + 1 < *nextEvent) {
        const int gap = *nextEvent - displayMinute_;
        displayMinute_ += gap > 12 ? std::max(1, gap / 4) : 1;
        emit simulationChanged();
        emit simCanvasUpdated();
        return;
    }

    std::string error;
    if (!simulation_->step(error)) {
        simTimer_.stop();
        simRunning_ = false;
        simStatusText_ = QStringLiteral("模拟异常：%1").arg(QString::fromStdString(error));
        emit simulationChanged();
        return;
    }
    displayMinute_ = simulation_->currentMinute();
    if (simulation_->finished()) {
        simTimer_.stop();
        simRunning_ = false;
        simPaused_ = false;
        simFinished_ = true;
        hasSimResult_ = true;
        lastResult_ = simulation_->result();
        simStatusText_ = QStringLiteral("模拟已完成，共办理 %1 位客户，可点击「保存结果」。")
                             .arg(lastResult_.records.size());
    } else {
        simStatusText_ = QStringLiteral("当前时间 %1 · 已办结 %2/%3 位客户")
                             .arg(currentTimeText())
                             .arg(servedCount())
                             .arg(customers_.size());
    }
    refreshSimSummary();
    emit simulationChanged();
    emit simCanvasUpdated();
}

// 界面用的是本轮已办完的客户。保存之后的记录页按选中营业日重新查库，不读动画中的半成品。
void A3Controller::refreshSimSummary() {
    const a3::DailyStatistics stats =
        a3::computeDailyStatistics(simulationRecords(), businessDate_.toStdString());
    simGeneralCount_ = stats.general.count;
    simGeneralAvgStay_ = formatAverageStay(stats.general);
    simSpecialCount_ = stats.special.count;
    simSpecialAvgStay_ = formatAverageStay(stats.special);
}

int A3Controller::existingRecordCountForSimDate() {
    if (!databaseReady_ || !hasSimResult_) {
        return -1;
    }
    QString error;
    const auto count = a3::countRecordsByDate(database_, lastResult_.businessDate, error);
    // 查询失败与当天没有记录含义不同。前者必须阻止覆盖，不能跳过确认。
    if (!count.has_value()) {
        simStatusText_ = QStringLiteral("无法核对当日记录，已停止保存。%1").arg(error);
        emit simulationChanged();
        return -1;
    }
    return *count;
}

// 用户同意覆盖之后才到这里。传给数据库的是完成当时保留的营业日和记录，不能临时拼一批新的。
bool A3Controller::saveSimulationResult() {
    if (!databaseReady_) {
        recordNotice_ = QStringLiteral("数据库尚未打开，无法保存。");
        recordNoticeIsError_ = true;
        emit recordsChanged();
        return false;
    }
    if (!hasSimResult_) {
        recordNotice_ = QStringLiteral("请先完成一次模拟再保存结果。");
        recordNoticeIsError_ = true;
        emit recordsChanged();
        return false;
    }
    // 这里传给数据库的是模拟完成时保留下来的日期和记录。表单后来显示什么不能改变这一批数据。
    // 保存失败沿原路返回，成功才重新查询更新后的记录。
    QString error;
    if (!a3::replaceRecordsForDate(database_, lastResult_.businessDate, lastResult_.records,
                                   error)) {
        recordNotice_ = QStringLiteral("保存失败（事务已回滚）：%1").arg(error);
        recordNoticeIsError_ = true;
        emit recordsChanged();
        return false;
    }
    const QString savedDate = QString::fromStdString(lastResult_.businessDate);
    highlightedTicket_ = -1;
    refreshBusinessDates();
    selectedDate_ = savedDate;
    refreshSavedRecords(savedDate);
    recordNotice_ = QStringLiteral("已保存 %1 的 %2 条记录。")
                        .arg(savedDate)
                        .arg(lastResult_.records.size());
    recordNoticeIsError_ = false;
    emit recordsChanged();
    return true;
}

void A3Controller::refreshBusinessDates() {
    if (!databaseReady_) {
        return;
    }
    QString error;
    const auto dates = a3::listBusinessDates(database_, error);
    if (!error.isEmpty()) {
        recordNotice_ = QStringLiteral("读取营业日列表失败：%1").arg(error);
        recordNoticeIsError_ = true;
        emit recordsChanged();
        return;
    }
    businessDates_.clear();
    for (const std::string& d : dates) {
        businessDates_.append(QString::fromStdString(d));
    }
    if (selectedDate_.isEmpty() || !businessDates_.contains(selectedDate_)) {
        selectedDate_ = businessDates_.isEmpty() ? businessDate_ : businessDates_.front();
    }
    // 保存后从数据库重新获取当天的记录和统计，确保列表、指标与时间轴来自同一批数据。
    refreshSavedRecords(selectedDate_);
    emit recordsChanged();
}

void A3Controller::selectDate(const QString& date) {
    if (date.trimmed().isEmpty()) {
        return;
    }
    selectedDate_ = date.trimmed();
    highlightedTicket_ = -1;
    recordNotice_.clear();
    recordNoticeIsError_ = false;
    refreshSavedRecords(selectedDate_);
    emit recordsChanged();
}

void A3Controller::refreshSavedRecords(const QString& date) {
    if (!databaseReady_ || date.isEmpty()) {
        savedRecords_.clear();
        generalServedCount_ = 0;
        generalAvgStayText_ = QStringLiteral("—");
        specialServedCount_ = 0;
        specialAvgStayText_ = QStringLiteral("—");
        emit savedCanvasUpdated();
        return;
    }
    QString error;
    savedRecords_ = a3::listRecordsByDate(database_, date.toStdString(), error);
    if (!error.isEmpty()) {
        recordNotice_ = QStringLiteral("读取当日记录失败：%1").arg(error);
        recordNoticeIsError_ = true;
    }
    const a3::DailyStatistics stats = a3::computeDailyStatistics(savedRecords_, date.toStdString());
    generalServedCount_ = stats.general.count;
    generalAvgStayText_ = formatAverageStay(stats.general);
    specialServedCount_ = stats.special.count;
    specialAvgStayText_ = formatAverageStay(stats.special);
    emit savedCanvasUpdated();
}

// 输入框可以写 005 或 5。先解析成同一个整数，再用当前营业日缩小查询范围。
bool A3Controller::searchTicket(const QString& ticketText) {
    if (!databaseReady_) {
        recordNotice_ = QStringLiteral("数据库尚未就绪。");
        recordNoticeIsError_ = true;
        emit recordsChanged();
        return false;
    }
    bool ok = false;
    const int ticket = ticketText.trimmed().toInt(&ok);
    if (!ok || ticket <= 0) {
        highlightedTicket_ = -1;
        recordNotice_ = QStringLiteral("请输入正整数取号编号（例如 003 或 3）。");
        recordNoticeIsError_ = true;
        emit recordsChanged();
        return false;
    }
    QString error;
    const auto found = a3::findRecord(database_, selectedDate_.toStdString(), ticket, error);
    if (!error.isEmpty()) {
        highlightedTicket_ = -1;
        recordNotice_ = error;
        recordNoticeIsError_ = true;
        emit recordsChanged();
        return false;
    }
    if (!found.has_value()) {
        highlightedTicket_ = -1;
        recordNotice_ = QStringLiteral("在 %1 中未找到编号 %2 的办理记录。")
                            .arg(selectedDate_, formatTicket(ticket));
        recordNoticeIsError_ = true;
        emit recordsChanged();
        return false;
    }
    highlightedTicket_ = found->ticketNumber;
    recordNotice_ =
        QStringLiteral("已定位 %1：%2（%3，%4 → %5，办理 %6 分钟）。")
            .arg(formatTicket(found->ticketNumber), QString::fromStdString(found->name),
                 found->serviceType == a3::ServiceType::Special ? QStringLiteral("特殊业务")
                                                                : QStringLiteral("一般业务"),
                 formatMinute(found->startMinute.value_or(0)),
                 formatMinute(found->endMinute.value_or(0)))
            .arg(found->serviceMinutes.value_or(0));
    recordNoticeIsError_ = false;
    emit recordsChanged();
    return true;
}

bool A3Controller::updateRecordItem(int ticketNumber, const QString& name, bool isSpecial,
                                    int arrivalMinute, int startMinute, int endMinute) {
    if (!databaseReady_) {
        return false;
    }
    a3::ServiceRecord updated;
    updated.businessDate = selectedDate_.toStdString();
    updated.ticketNumber = ticketNumber;
    updated.name = name.trimmed().toStdString();
    updated.serviceType = isSpecial ? a3::ServiceType::Special : a3::ServiceType::General;
    // 更正后按结束减开始重新计算办理时长。开始和结束改了，旧时长就不能继续用。
    // 数据库更新成功后重读当天记录，重新算分类平均数，不会倒回去改变这天的叫号顺序。
    updated.arrivalMinute = arrivalMinute;
    updated.startMinute = startMinute;
    updated.endMinute = endMinute;
    // 用户只填三个时间。时长从结束减开始推出来，避免同一条记录有两套互相矛盾的数字。
    updated.serviceMinutes = endMinute - startMinute;

    QString error;
    if (!a3::updateRecord(database_, selectedDate_.toStdString(), ticketNumber, updated, error)) {
        recordNotice_ = QStringLiteral("更正失败：%1").arg(error);
        recordNoticeIsError_ = true;
        emit recordsChanged();
        return false;
    }
    refreshSavedRecords(selectedDate_);
    highlightedTicket_ = ticketNumber;
    recordNotice_ = QStringLiteral("已更正 %1 的办理记录，并重新计算当日统计。")
                        .arg(formatTicket(ticketNumber));
    recordNoticeIsError_ = false;
    emit recordsChanged();
    return true;
}

} // namespace studio
