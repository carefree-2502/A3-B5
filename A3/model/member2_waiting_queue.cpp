// 一般和特殊客户各排一队。每队有头尾两个指针，节点只有 next，不能往回走。

#include "member2_waiting_queue.hpp"

#include <utility>

namespace a3 {

// 手写节点：内部队列只由 next 指针串起来，不使用任何 STL 容器。
struct WaitingQueue::Node {
    Customer data;
    Node* next = nullptr;
};

WaitingQueue::~WaitingQueue() {
    clear();
}

Customer WaitingQueue::enqueue(Customer customer) {
    // 两种业务共用计数器，取完号才分流。若在各自队里编号，两个人都可能拿到 001。
    customer.ticketNumber = nextTicketNumber_++;

    // 节点拥有一份客户数据，入队函数返回后，链表不依赖参数原来的地址。
    Node* node = new Node{std::move(customer), nullptr};
    if (node->data.serviceType == ServiceType::Special) {
        // 非空时旧尾巴指向新人，空队则没有旧尾巴，必须先给队首赋值。
        // 两种情况最后都把尾指针移到新节点，不需要从头遍历。
        if (specialTail_ != nullptr) {
            specialTail_->next = node;
        } else {
            specialHead_ = node;
        }
        specialTail_ = node;
    } else {
        if (generalTail_ != nullptr) {
            generalTail_->next = node;
        } else {
            generalHead_ = node;
        }
        generalTail_ = node;
    }
    return node->data;
}

std::optional<Customer> WaitingQueue::callNext(WindowType windowType) {
    // 从指定队列摘掉队首节点；空队列返回 nullopt，不消耗号码。
    // 形参是指针的引用。普通指针传值只能改副本，删完节点后外面的头指针会悬空。
    auto popFront = [](Node*& head, Node*& tail) -> std::optional<Customer> {
        if (head == nullptr) {
            return std::nullopt;
        }
        Node* node = head;
        // 先保存后继，再释放原队首。最后一人离开时，尾指针也正指向即将删除的节点。
        head = node->next;
        if (head == nullptr) {
            tail = nullptr;
        }
        std::optional<Customer> customer = std::move(node->data);
        delete node;
        return customer;
    };

    // 一般窗口只看一般队。特殊窗口即使看到更早到的一般客户，也优先叫特殊客户。
    if (windowType == WindowType::General) {
        return popFront(generalHead_, generalTail_);
    }
    // 特殊窗口优先特殊客户，特殊队列为空时才接一般客户。
    if (auto specialCustomer = popFront(specialHead_, specialTail_)) {
        return specialCustomer;
    }
    return popFront(generalHead_, generalTail_);
}

// 为了显示排队顺序才复制快照，读完不改变头尾。这里是线性时间，入队和出队的指针操作是常数时间。
std::vector<Customer> WaitingQueue::generalCustomers() const {
    std::vector<Customer> customers;
    for (const Node* node = generalHead_; node != nullptr; node = node->next) {
        customers.push_back(node->data);
    }
    return customers;
}

std::vector<Customer> WaitingQueue::specialCustomers() const {
    std::vector<Customer> customers;
    for (const Node* node = specialHead_; node != nullptr; node = node->next) {
        customers.push_back(node->data);
    }
    return customers;
}

void WaitingQueue::clear() {
    // 析构和重新模拟都要清理两条链。逐个取走节点，不能只把头指针置空，否则后面的内存就找不回了。
    auto release = [](Node*& head, Node*& tail) {
        while (head != nullptr) {
            Node* node = head;
            head = node->next;
            delete node;
        }
        tail = nullptr;
    };
    release(generalHead_, generalTail_);
    release(specialHead_, specialTail_);
    nextTicketNumber_ = 1;
}

} // namespace a3
