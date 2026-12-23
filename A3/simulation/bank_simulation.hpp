// 固定样例里 08:10 的 005 要等到 08:16。沿 processArrival、assignIdleWindows、processCompletion 看原因。
// 实现细节见同目录 bank_simulation.cpp。

#pragma once

#include "../model/customer.hpp"
#include "../model/event_list.hpp"
#include "../model/member2_waiting_queue.hpp"
#include "../model/record.hpp"
#include "../model/window.hpp"

#include <optional>
#include <random>
#include <string>
#include <vector>

namespace a3 {

// 一次模拟的输入：营业日、已检查的客户列表、窗口配置，可选随机种子。
// 客户列表里指定了 fixedServiceMinutes 的按固定时长办理，否则在叫号时随机生成。
struct SimulationRequest {
    std::string businessDate; // YYYY-MM-DD
    std::vector<Customer> customers;
    SimulationConfig config;
    std::optional<unsigned int> randomSeed; // 指定后便于复现同一批随机时长
};

// 一次模拟的交付结果：营业日与全部办理记录（按取号编号升序）。
struct SimulationResult {
    std::string businessDate;
    std::vector<ServiceRecord> records;
};

// 启动前校验营业日格式、到达时间 0–719、指定办理时长范围与窗口数量。
// 通过时清空 error；失败时返回 false，并给出可直接显示给用户的原因。
bool validateSimulationRequest(const SimulationRequest& request, std::string& error);

// 银行模拟：先把到达事件装入有序事件链表，再逐时间点推进。
// 同一分钟严格按「先办结、再入队、最后叫号」处理，叫号顺序与窗口编号一致。
class BankSimulation {
public:
    BankSimulation() = default;
    BankSimulation(const BankSimulation&) = delete;
    BankSimulation& operator=(const BankSimulation&) = delete;

    // 校验并装载一次模拟；重复调用会清空上一次的窗口、队列、事件与记录。
    bool prepare(const SimulationRequest& request, std::string& error);

    // 处理下一个时间点（该分钟的全部办结、到达与叫号）。
    // 已结束、尚未装载或内部状态异常时返回 false，异常原因写入 error。
    bool step(std::string& error);

    bool prepared() const { return prepared_; }
    bool finished() const { return finished_; }

    // 最近一次处理完的时间点；尚未推进时为 0，表示 08:00 刚开门。
    int currentMinute() const { return currentMinute_; }

    // 下一个有事件的时间点；事件链表为空时返回空，供界面在空档分钟只推进时钟。
    std::optional<int> nextEventMinute() const { return events_.earliestMinute(); }

    const std::string& businessDate() const { return businessDate_; }
    const SimulationConfig& config() const { return config_; }

    // 窗口与队列的实时快照，供模拟页在每次 step 后刷新界面。
    const std::vector<Window>& windows() const { return windows_; }
    const WaitingQueue& waitingQueue() const { return queue_; }
    const std::vector<ServiceRecord>& records() const { return records_; }

    // 指定窗口当前办理的开始时间；窗口空闲或编号不存在时返回空。
    std::optional<int> windowStartMinute(int windowNumber) const;

    // 汇总交付结果：营业日 + 按取号编号升序排列的完整记录。
    SimulationResult result() const;

private:
    void resetState();
    void processCompletion(const Event& event);
    void processArrival(const Event& event);
    void assignIdleWindows(int minute);
    int drawServiceMinutes(ServiceType serviceType);

    std::string businessDate_;
    SimulationConfig config_;
    EventList events_;
    WaitingQueue queue_;
    std::vector<Window> windows_;
    std::vector<std::optional<int>> windowStartMinutes_;
    std::vector<ServiceRecord> records_;
    std::mt19937 random_;
    int currentMinute_ = 0;
    bool prepared_ = false;
    bool finished_ = false;
};

// 一次性跑完整场模拟：校验失败或状态异常时返回 false，且不修改 result。
bool runBankSimulation(const SimulationRequest& request, SimulationResult& result,
                       std::string& error);

} // namespace a3
