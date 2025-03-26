#pragma once

#include <atomic>
#include <optional>

template <class T>
class MPSCQueue {
    struct Node {
        T value;
        Node* next;

        Node(T value) : value(std::move(value)), next(nullptr) {
        }
    };

public:
    void Push(T value) {
        Node* new_head = new Node(std::move(value));

        while (!head_.compare_exchange_weak(new_head->next, new_head)) {
            new_head->next = head_.load();
        }
    }

    std::optional<T> Pop() {
        while (Node* head = head_.load()) {
            if (head_.compare_exchange_weak(head, head->next)) {
                T value = std::move(head->value);
                delete head;

                return value;
            }
        }

        return std::nullopt;
    }

    void DequeueAll(auto&& callback) {
        Node* head = head_.exchange(nullptr);

        while (head) {
            callback(std::move(head->value));

            Node* next = head->next;
            delete head;

            head = next;
        }
    }

    ~MPSCQueue() {
        DequeueAll([](T&&) {});
    }

private:
    std::atomic<Node*> head_;
};
