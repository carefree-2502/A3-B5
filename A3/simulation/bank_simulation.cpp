// prepare 摆好窗口、插入到达事件。每次 step 处理一个事件时刻。result 取出本轮记录。

#include "bank_simulation.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <utility>

namespace a3 {
namespace {

// 窗口数量的防御性上限：只拦截明显异常的输入，避免按错误参数一次性申请过量内存。
// 正常营业场景远小于该值，设置界面也会用更小的范围限制。
constexpr int maxWindowCount = 1000;

// 营业日要求写成 YYYY-MM-DD：数据库按文本比较营业日，格式不统一会破坏分组与覆盖判断。
// 这里只检查格式与月日范围，不校验某个月具体有多少天，具体日期由选日控件保证合法。
bool isValidBusinessDate(const std::string& businessDate) {
    if (businessDate.size() != 10) {
        return false;
    }
    for (std::size_t index = 0; index < businessDate.size(); ++index) {
        const char character = businessDate[index];
        if (index == 4 || index == 7) {
            if (character != '-') {
                return false;
            }
        } else if (character < '0' || character > '9') {
            return false;
        }
    }
    const int month = (businessDate[5] - '0') * 10 + (businessDate[6] - '0');
    const int day = (businessDate[8] - '0') * 10 + (businessDate[9] - '0');
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

// 业务类型对应的办理时长上限：一般业务 1–5 分钟，特殊业务 1–15 分钟。
int maxServiceMinutes(ServiceType serviceType) {
    return serviceType == ServiceType::Special ? 15 : 5;
}

std::string serviceTypeName(ServiceType serviceType) {
    return serviceType == ServiceType::Special ? "特殊业务" : "一般业务";
}

// 姓名不能为空或全为空白，与记录入库前的校验保持一致。
bool isBlankName(const std::string& name) {
    return std::all_of(name.begin(), name.end(), [](unsigned char character) {
        return std::isspace(character) != 0;
    });
}

// 把校验信息拼成「第 N 位客户（姓名）……」的格式，方便导入后直接定位出错行。
std::string customerPrefix(std::size_t index, const Customer& customer) {
    return "第 " + std::to_string(static_cast<int>(index) + 1) + " 位客户（" + customer.name + "）";
}

} // namespace

// 即使绕过录入页直接调用核心也要检查。到达只能在开门后 0 到 719 分钟，办结可以超过 720。
bool validateSimulationRequest(const SimulationRequest& request, std::string& error) {
    if (!isValidBusinessDate(request.businessDate)) {
        error = "营业日必须是 YYYY-MM-DD 格式，例如 2026-12-01。";
        return false;
    }
    // 即使一般窗口为零，特殊窗口也能把两类人办完。反过来只开一般窗口，特殊客户就可能一直等。
    // 所以核心允许零个一般窗口，特殊窗口至少保留一个。界面另有限制，不要把两个上限混用。
    if (request.config.generalWindowCount < 0 || request.config.generalWindowCount > maxWindowCount) {
        error = "一般窗口数必须在 0 到 " + std::to_string(maxWindowCount) + " 之间。";
        return false;
    }
    if (request.config.specialWindowCount < 1 ||
        request.config.specialWindowCount > maxWindowCount) {
        error = "特殊窗口数必须在 1 到 " + std::to_string(maxWindowCount) + " 之间。";
        return false;
    }

    for (std::size_t index = 0; index < request.customers.size(); ++index) {
        const Customer& customer = request.customers[index];
        if (isBlankName(customer.name)) {
            error = "第 " + std::to_string(static_cast<int>(index) + 1) + " 位客户的姓名不能为空。";
            return false;
        }
        // 08:00 开门到 19:59 之间才接受新客户，对应 0 至 719 分钟。
        if (customer.arrivalMinute < 0 ||
            customer.arrivalMinute >= SimulationConfig::businessMinutes) {
            error = customerPrefix(index, customer) + "的到达时间 " +
                    std::to_string(customer.arrivalMinute) +
                    " 分钟不合法，只有 08:00–19:59（0–719 分钟）可以到达。";
            return false;
        }
        if (customer.fixedServiceMinutes.has_value()) {
            const int minutes = *customer.fixedServiceMinutes;
            const int upper = maxServiceMinutes(customer.serviceType);
            if (minutes < 1 || minutes > upper) {
                error = customerPrefix(index, customer) + "的指定办理时长 " +
                        std::to_string(minutes) + " 分钟不合法，" +
                        serviceTypeName(customer.serviceType) + "只能是 1–" +
                        std::to_string(upper) + " 分钟。";
                return false;
            }
        }
    }

    error.clear();
    return true;
}

// 重新模拟时要一起清除旧事件、排队客户和窗口占用，否则同一个人可能在下一轮又被叫到。
void BankSimulation::resetState() {
    events_.clear();
    queue_.clear();
    windows_.clear();
    windowStartMinutes_.clear();
    records_.clear();
    businessDate_.clear();
    config_ = SimulationConfig{};
    currentMinute_ = 0;
    prepared_ = false;
    finished_ = false;
}

// 这一步只把已知的到达时刻排好。客户什么时候办完，要等叫到号、确定开始时间后才知道。
// 一次模拟先重置上一轮，再检查新请求。校验失败就停下来，不能继续沿用旧队伍。
// 固定时长的样例不依赖抽签，单步和一键跑完才方便逐条比对。
bool BankSimulation::prepare(const SimulationRequest& request, std::string& error) {
    resetState();
    if (!validateSimulationRequest(request, error)) {
        return false;
    }

    businessDate_ = request.businessDate;
    config_ = request.config;
    if (request.randomSeed.has_value()) {
        random_.seed(*request.randomSeed);
    } else {
        std::random_device device;
        random_.seed(device());
    }

    // 一般窗口从 1 开始编号，特殊窗口接着编号；编号顺序同时决定同一分钟的优先叫号顺序。
    // 先预留足够放下所有窗口的空间，此时还没创建任何一个窗口元素。
    // 每执行一次 push_back 才真正多一个窗口。若先 resize 再追加，就会多出一批默认窗口。
    const int totalWindows = config_.generalWindowCount + config_.specialWindowCount;
    windows_.reserve(static_cast<std::size_t>(totalWindows));
    int nextNumber = 1;
    for (int index = 0; index < config_.generalWindowCount; ++index) {
        Window window;
        window.number = nextNumber++;
        window.type = WindowType::General;
        windows_.push_back(window);
    }
    for (int index = 0; index < config_.specialWindowCount; ++index) {
        Window window;
        window.number = nextNumber++;
        window.type = WindowType::Special;
        windows_.push_back(window);
    }
    windowStartMinutes_.assign(windows_.size(), std::nullopt);

    // 到达事件按客户列表顺序插入；同一分钟的客户因此保持列表顺序，保证发号顺序可复现。
    // 准备阶段只知道到达时刻，还不知道客户会排多久，所以这里只入到达事件。
    // 一个人也没有时，准备成功和已经结束可以同时成立。
    for (const Customer& customer : request.customers) {
        events_.insertArrival(customer.arrivalMinute, customer);
    }

    currentMinute_ = 0;
    prepared_ = true;
    finished_ = events_.empty();
    error.clear();
    return true;
}

bool BankSimulation::step(std::string& error) {
    if (!prepared_) {
        error = "模拟尚未装载，请先调用 prepare。";
        return false;
    }
    if (finished_) {
        error.clear();
        return false;
    }

    // 模拟钟跳到下一件事。比如 08:06 之后如果最早是 08:10，就无需让算法空跑三分钟。
    const std::optional<int> nextMinute = events_.earliestMinute();
    if (!nextMinute.has_value()) {
        finished_ = true;
        error.clear();
        return false;
    }
    const int minute = *nextMinute;

    // 该分钟的事件已按「办结先于到达、同类按插入顺序」排好，逐个取出即可。
    // 叫号统一放在全部事件之后，因此同一分钟的到达客户也能立刻被空闲窗口叫到。
    // 例如第 5 分钟特殊窗口刚空出来，恰好又来一位特殊客户。先把这一分钟的事件全部取完。
    // 如果办结后立刻叫号，等在一般队的人可能先占掉这个窗口，刚到的特殊客户反而得等。
    while (events_.earliestMinute() == nextMinute) {
        const std::optional<Event> event = events_.takeEarliest();
        if (!event.has_value()) {
            break;
        }
        // 同一分钟可能有多个窗口空出。先把这一分钟的输入都处理完，才能让特殊窗口看到刚来的特殊客户。
        if (event->type == EventType::Completion) {
            processCompletion(*event);
        } else {
            processArrival(*event);
        }
    }

    // 只在循环外统一叫号。若每办结一个人就叫一次，特殊窗口可能提前接走一般客户。
    assignIdleWindows(minute);
    currentMinute_ = minute;

    // 表空表示没有下一次到达或办结。如果此时还有人排队，单靠等时间已经无法让他们前进。
    // 因此这里把队伍滞留视为错误。只判断关门时间会漏掉晚到但尚未办完的客户。
    if (events_.empty()) {
        // 事件耗尽时必须已经没有客户排队：每个到达都会发号入队，
        // 只要还有排队客户，就必然存在能叫号的空闲窗口或未处理的办结事件。
        if (!queue_.generalCustomers().empty() || !queue_.specialCustomers().empty()) {
            error = "模拟状态异常：事件已处理完但仍有客户在排队。";
            return false;
        }
        finished_ = true;
    }

    error.clear();
    return true;
}

// 窗口编号给人看，从 1 开始。数组下标从 0 开始。按窗口找回开始时刻，拼出一条完整记录。
void BankSimulation::processCompletion(const Event& event) {
    const std::size_t index = static_cast<std::size_t>(event.windowNumber - 1);
    if (index >= windows_.size()) {
        return; // 办结事件由窗口创建，编号必然合法；这里防御越界，避免脏数据破坏内存。
    }

    // 开始时间来自该窗口的实时状态，办结时间减去开始时间就是实际办理时长。
    const std::optional<int> startMinute = windowStartMinutes_[index];
    ServiceRecord record;
    record.businessDate = businessDate_;
    record.ticketNumber = event.customer.ticketNumber;
    record.name = event.customer.name;
    record.serviceType = event.customer.serviceType;
    record.arrivalMinute = event.customer.arrivalMinute;
    record.startMinute = startMinute;
    record.endMinute = event.minute;
    if (startMinute.has_value()) {
        record.serviceMinutes = event.minute - *startMinute;
    }
    records_.push_back(record);

    windows_[index].currentCustomer.reset();
    windowStartMinutes_[index] = std::nullopt;
}

void BankSimulation::processArrival(const Event& event) {
    // 发号与按业务类型入队都由队列完成，模拟只负责在正确的分钟把客户交给它。
    queue_.enqueue(event.customer);
}

void BankSimulation::assignIdleWindows(int minute) {
    // 按窗口编号从小到大依次叫号：一般窗口编号在前，同一分钟两类窗口都空闲时一般业务先被一般窗口接走。
    // 空不空由窗口判断，该叫谁由队列判断。这样窗口不用知道队列节点怎样连接。
    // 第 10 分钟三个一般窗口都是空的，但 005 办特殊业务，仍得等四号窗口空出来。
    for (std::size_t index = 0; index < windows_.size(); ++index) {
        Window& window = windows_[index];
        if (window.isBusy()) {
            continue;
        }

        // 只把窗口类型交给队列。谁优先、能不能跨队都在 callNext 里判断，这里不再维护第二套规则。
        const std::optional<Customer> called = queue_.callNext(window.type);
        if (!called.has_value()) {
            continue; // 没有合适的客户时窗口保持空闲，也不消耗号码。
        }

        // 固定时长让测试每次都能算出同一结果。没指定才抽取，而且上限取决于业务类别，不取决于窗口。
        // 办理时长看客户的业务类型。一般客户即使被特殊窗口接待，也按一般业务的时长规则办理。
        // 只有叫到他以后才知道开始时刻。这时把未来的办结事件插回同一条有序链。
        int serviceMinutes = 0;
        if (called->fixedServiceMinutes.has_value()) {
            serviceMinutes = *called->fixedServiceMinutes;
        } else {
            serviceMinutes = drawServiceMinutes(called->serviceType);
        }

        window.currentCustomer = *called;
        windowStartMinutes_[index] = minute;
        // 005 在第 10 分钟到达、第 16 分钟叫到，办 8 分钟。办结事件是 16 + 8，不能用 10 + 8。
        events_.insertCompletion(minute + serviceMinutes, *called, window.number);
    }
}

int BankSimulation::drawServiceMinutes(ServiceType serviceType) {
    std::uniform_int_distribution<int> distribution(1, maxServiceMinutes(serviceType));
    return distribution(random_);
}

std::optional<int> BankSimulation::windowStartMinute(int windowNumber) const {
    if (windowNumber < 1 || static_cast<std::size_t>(windowNumber) > windowStartMinutes_.size()) {
        return std::nullopt;
    }
    return windowStartMinutes_[static_cast<std::size_t>(windowNumber - 1)];
}

SimulationResult BankSimulation::result() const {
    SimulationResult result;
    result.businessDate = businessDate_;
    result.records = records_;
    std::sort(result.records.begin(), result.records.end(),
              [](const ServiceRecord& left, const ServiceRecord& right) {
                  return left.ticketNumber < right.ticketNumber;
              });
    return result;
}

// 不需要动画时连续调用同一个 step。可以把这条路径的输出与界面手动单步的结果逐条核对。
bool runBankSimulation(const SimulationRequest& request, SimulationResult& result,
                       std::string& error) {
    BankSimulation simulation;
    if (!simulation.prepare(request, error)) {
        return false;
    }
    while (!simulation.finished()) {
        if (!simulation.step(error)) {
            return false;
        }
    }
    result = simulation.result();
    error.clear();
    return true;
}

} // namespace a3
