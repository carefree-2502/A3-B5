#include "event_list.hpp"

#include <utility>

namespace a3 {

// 手写节点：链表只靠 next 指针串联，不使用任何 STL 容器。
struct EventList::Node {
    Event data;
    Node* next = nullptr;
};

namespace {

// 事件种类的排序值：办结（0）必须排在到达（1）之前。
int rankOf(EventType type) {
    return type == EventType::Completion ? 0 : 1;
}

// 判断 left 是否严格排在 right 之前；排序键相同则视为同一位置，由插入逻辑保证先后。
bool comesBefore(const Event& left, const Event& right) {
    if (left.minute != right.minute) {
        return left.minute < right.minute;
    }
    return rankOf(left.type) < rankOf(right.type);
}

} // namespace

EventList::~EventList() {
    clear();
}

void EventList::insertArrival(int minute, const Customer& customer) {
    Event event;
    event.type = EventType::Arrival;
    event.minute = minute;
    event.customer = customer;
    insert(std::move(event));
}

void EventList::insertCompletion(int minute, const Customer& customer, int windowNumber) {
    Event event;
    event.type = EventType::Completion;
    event.minute = minute;
    event.customer = customer;
    event.windowNumber = windowNumber;
    insert(std::move(event));
}

void EventList::insert(Event event) {
    auto* node = new Node{std::move(event), nullptr};

    // 常见情况是新事件不早于链表尾部，直接追加可避免每次都从头扫描。
    // 只有事件真正早于尾节点时才需要从头找到第一个更大的节点。
    if (tail_ != nullptr && !comesBefore(node->data, tail_->data)) {
        tail_->next = node;
        tail_ = node;
        ++size_;
        return;
    }

    Node* previous = nullptr;
    Node* current = head_;
    while (current != nullptr && !comesBefore(node->data, current->data)) {
        previous = current;
        current = current->next;
    }

    node->next = current;
    if (previous == nullptr) {
        head_ = node;
    } else {
        previous->next = node;
    }
    if (current == nullptr) {
        tail_ = node;
    }
    ++size_;
}

std::optional<Event> EventList::takeEarliest() {
    if (head_ == nullptr) {
        return std::nullopt;
    }
    Node* node = head_;
    head_ = node->next;
    if (head_ == nullptr) {
        tail_ = nullptr;
    }
    --size_;
    std::optional<Event> event = std::move(node->data);
    delete node;
    return event;
}

std::optional<int> EventList::earliestMinute() const {
    if (head_ == nullptr) {
        return std::nullopt;
    }
    return head_->data.minute;
}

void EventList::clear() {
    while (head_ != nullptr) {
        Node* node = head_;
        head_ = node->next;
        delete node;
    }
    tail_ = nullptr;
    size_ = 0;
}

} // namespace a3
