// 这条链表回答下一件事何时发生。队列回答下一位叫谁，两者分别按时间和排队顺序组织。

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
// 事件先比发生时间，再比类别。办结排在到达前面，先把窗口腾出来。
// 同刻同类在比较器里相等，真正让顺序稳定的是插入时越过那些已有的相等节点。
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
    // 比较时先看分钟，再看类型。相同分钟、相同类型不算更早，这样同到的客户按原名单取号。
    auto* node = new Node{std::move(event), nullptr};

    // 常见情况是新事件不早于链表尾部，直接追加可避免每次都从头扫描。
    // 只有事件真正早于尾节点时才需要从头找到第一个更大的节点。
    // 只要新事件没有比尾事件更早，直接接尾就能保持有序。名单已经按到达时间排好时尤其省事。
    // 后续产生的办结事件可能比尾部早，所以仍然需要下面的通用插入过程。
    if (tail_ != nullptr && !comesBefore(node->data, tail_->data)) {
        tail_->next = node;
        tail_ = node;
        ++size_;
        return;
    }

    // 走到第一个严格更晚的事件才停。新节点先接上后半段，再由前驱指向它。
    // 若没有前驱，说明它应该成为新的表头，不能访问空指针。
    Node* previous = nullptr;
    Node* current = head_;
    // 循环结束时，previous 在新节点前面，current 是第一个严格更晚的节点。
    // 如果改成见到相等就停，新到的人会插到老客户前面，顺序会被颠倒。
    while (current != nullptr && !comesBefore(node->data, current->data)) {
        previous = current;
        current = current->next;
    }

    // 先接后半条链，再从前面接入新节点。表头插入时没有前驱，只能直接改 head_。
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

// 链表平时就按时刻排好，所以取最早事件只摘表头。代价留在插入阶段，乱序插入可能扫描整条链。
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
