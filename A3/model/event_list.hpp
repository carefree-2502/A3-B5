// 读 insert 看怎样找到位置，读 takeEarliest 看怎样取走头节点并维护尾指针。
// 实现细节见同目录 event_list.cpp。

#pragma once

#include "customer.hpp"

#include <cstddef>
#include <optional>

namespace a3 {

// 事件种类：同一分钟内办结必须排在到达之前，所以办结的排序值更小。
enum class EventType { Completion, Arrival };

// 有序事件链表中的一条事件。到达事件只用到 customer 和 minute；
// 办结事件额外记录办完的窗口编号，用于回填该窗口的开始办理时间。
struct Event {
    EventType type = EventType::Arrival;
    int minute = 0; // 距当天 08:00 的分钟数
    Customer customer;
    int windowNumber = 0; // 仅办结事件使用
};

// 手写有序链表：按（时间，事件种类，插入顺序）升序维护事件。
// 同一分钟先取出全部办结事件，再按插入顺序取出到达事件，正好对应模拟的三个阶段。
class EventList {
public:
    EventList() = default;
    ~EventList();
    EventList(const EventList&) = delete;
    EventList& operator=(const EventList&) = delete;

    // 插入到达事件：客户在 minute 到达，尚未取号。
    void insertArrival(int minute, const Customer& customer);

    // 插入办结事件：customer 在 minute 从 windowNumber 号窗口办完。
    void insertCompletion(int minute, const Customer& customer, int windowNumber);

    // 取出最早事件并从链表中删除；链表为空时返回空。
    std::optional<Event> takeEarliest();

    // 最早事件的时间；链表为空时返回空，便于判断是否处理到下一个时间点。
    std::optional<int> earliestMinute() const;

    bool empty() const { return head_ == nullptr; }
    std::size_t size() const { return size_; }

    // 释放全部节点；每次新模拟前由外部调用或析构时自动调用。
    void clear();

private:
    struct Node; // 在 .cpp 中定义，手写节点和 next 指针

    // 按排序规则插入一条事件，相同排序键追加到已有事件之后，保证同类事件按插入顺序取出。
    void insert(Event event);

    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;
};

} // namespace a3
