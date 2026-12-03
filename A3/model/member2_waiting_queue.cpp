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

WaitingQueue::WaitingQueue(const WaitingQueue& other)
    : nextTicketNumber_(other.nextTicketNumber_) {
    auto copyNodes = [](const Node* source, Node*& head, Node*& tail) {
        try {
            for (; source != nullptr; source = source->next) {
                Node* node = new Node{source->data, nullptr};
                if (tail != nullptr) {
                    tail->next = node;
                } else {
                    head = node;
                }
                tail = node;
            }
        } catch (...) {
            while (head != nullptr) {
                Node* node = head;
                head = node->next;
                delete node;
            }
            tail = nullptr;
            throw;
        }
    };

    copyNodes(other.generalHead_, generalHead_, generalTail_);
    try {
        copyNodes(other.specialHead_, specialHead_, specialTail_);
    } catch (...) {
        clear();
        throw;
    }
}

WaitingQueue& WaitingQueue::operator=(const WaitingQueue& other) {
    if (this != &other) {
        WaitingQueue copy(other);
        std::swap(generalHead_, copy.generalHead_);
        std::swap(generalTail_, copy.generalTail_);
        std::swap(specialHead_, copy.specialHead_);
        std::swap(specialTail_, copy.specialTail_);
        std::swap(nextTicketNumber_, copy.nextTicketNumber_);
    }
    return *this;
}

Customer WaitingQueue::enqueue(Customer customer) {
    customer.ticketNumber = nextTicketNumber_++;

    Node* node = new Node{std::move(customer), nullptr};
    if (node->data.serviceType == ServiceType::Special) {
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
    auto popFront = [](Node*& head, Node*& tail) -> std::optional<Customer> {
        if (head == nullptr) {
            return std::nullopt;
        }
        Node* node = head;
        head = node->next;
        if (head == nullptr) {
            tail = nullptr;
        }
        std::optional<Customer> customer = std::move(node->data);
        delete node;
        return customer;
    };

    if (windowType == WindowType::General) {
        return popFront(generalHead_, generalTail_);
    }
    // 特殊窗口优先特殊客户，特殊队列为空时才接一般客户。
    if (auto specialCustomer = popFront(specialHead_, specialTail_)) {
        return specialCustomer;
    }
    return popFront(generalHead_, generalTail_);
}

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
