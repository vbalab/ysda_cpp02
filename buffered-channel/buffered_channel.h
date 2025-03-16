#pragma once

#include <memory>
#include <atomic>
#include <cstdint>
#include <optional>
#include <stdexcept>

template <class T>
class BufferedChannel {
public:
    explicit BufferedChannel(uint32_t size) : capacity_(size), head_(new Node), tail_(head_.get()) {
    }

    template <typename U>
    void Send(U&& value) {
        if (closed_.load()) {
            throw std::runtime_error("Can't send to closed channel.");
        }

        n_writing_.fetch_add(1);

        std::shared_ptr<T> data = std::make_shared<T>(std::forward<U>(value));
        std::unique_ptr<Node> new_node = std::make_unique<Node>();
        Node* new_tail = new_node.get();

        while (writing_flag_.exchange(true)) {
        }
        while (size_.load() == capacity_) {
        }

        // push():
        tail_->data = data;
        tail_->next = std::move(new_node);
        tail_ = new_tail;
        size_.fetch_add(1);

        n_writing_.fetch_sub(1);
        writing_flag_.store(false);
    }

    std::optional<T> Recv() {
        while (reading_flag_.exchange(true)) {
        }
        while (size_.load() == 0) {
            if (closed_.load() && n_writing_.load() == 0) {
                reading_flag_.store(false);

                return std::nullopt;
            }
        }

        // pop():
        T value = std::move(*head_->data);
        head_ = std::move(head_->next);

        size_.fetch_sub(1);
        reading_flag_.store(false);

        return std::move(value);
    }

    void Close() {
        closed_.store(true);
    }

private:
    struct Node {
        std::shared_ptr<T> data;
        std::unique_ptr<Node> next;
    };

private:
    const size_t capacity_;
    std::atomic<size_t> size_ = 0;
    std::unique_ptr<Node> head_;
    Node* tail_;
    std::atomic<bool> closed_ = false;

    std::atomic<bool> writing_flag_ = false;
    std::atomic<bool> reading_flag_ = false;
    std::atomic<size_t> n_writing_ = 0;
};
