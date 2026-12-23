// 跟着 001 一般、002 特殊、003 一般走一遍。依次开一般窗、特殊窗、特殊窗，叫到 001、002、003。
// 实现细节见同目录 member2_waiting_queue.cpp。

#pragma once

#include "customer.hpp"
#include "window.hpp"

#include <optional>
#include <vector>

namespace a3 {

// 取号与排队：一般业务、特殊业务各一条手写链表队列。
// 号码从 1 开始连续发放，两类客户共用同一套号码。
class WaitingQueue {
public:
    WaitingQueue() = default;
    ~WaitingQueue();
    WaitingQueue(const WaitingQueue&) = delete;
    WaitingQueue& operator=(const WaitingQueue&) = delete;

    // 客户到达时调用一次：发放号码、按业务类型入队，返回带号码的副本。
    Customer enqueue(Customer customer);

    // 空闲窗口叫号：一般窗口只取一般队列；特殊窗口先取特殊队列，空时取一般队列。
    // 没有合适客户时返回 std::nullopt，不改队列、不消耗号码。
    std::optional<Customer> callNext(WindowType windowType);

    // 从队首到队尾的副本，供界面展示；不改变队列。
    std::vector<Customer> generalCustomers() const;
    std::vector<Customer> specialCustomers() const;

    // 清空两条队列并把下一号码重置为 1；每次新模拟前调用。
    void clear();

private:
    struct Node; // 在 .cpp 中定义，手写节点和 next 指针
    Node* generalHead_ = nullptr;
    Node* generalTail_ = nullptr;
    Node* specialHead_ = nullptr;
    Node* specialTail_ = nullptr;
    int nextTicketNumber_ = 1;
};

} // namespace a3
