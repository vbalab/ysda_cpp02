#pragma once

#include <mutex>
#include <memory>
#include <atomic>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <condition_variable>

template <class T>
class BufferedChannel {
public:
    explicit BufferedChannel(uint32_t size)
        : capacity_(size), size_(0), head_(new Node), tail_(head_.get()), closed_(false) {
    }

    template <typename U>
    void Send(U&& value) {
        if (closed_.load()) {
            throw std::runtime_error("Can't send to closed channel.");
        }
        writing_.fetch_add(1);

        std::shared_ptr<T> data = std::make_shared<T>(std::forward<U>(value));
        std::unique_ptr<Node> new_node = std::make_unique<Node>();
        Node* new_tail = new_node.get();

        std::unique_lock<std::mutex> lock(tail_mutex_);
        write_cv_.wait(lock, [&] { return size_.load() < capacity_; });

        // push():
        tail_->data = data;
        tail_->next = std::move(new_node);
        tail_ = new_tail;
        size_.fetch_add(1);

        lock.unlock();

        writing_.fetch_sub(1);

        read_cv_.notify_all();
    }

    std::optional<T> Recv() {
        std::unique_lock<std::mutex> lock(head_mutex_);
        while (size_.load() == 0) {
            if (closed_.load() && writing_.load() == 0) {
                return std::nullopt;
            }

            read_cv_.wait(lock);
        }

        // pop():
        T value = std::move(*head_->data);
        head_ = std::move(head_->next);
        size_.fetch_sub(1);

        lock.unlock();

        write_cv_.notify_one();

        return std::move(value);
    }

    void Close() {
        closed_.store(true);

        read_cv_.notify_all();
    }

private:
    struct Node {
        std::shared_ptr<T> data;
        std::unique_ptr<Node> next;
    };

private:
    const size_t capacity_;
    std::atomic<size_t> size_;
    std::unique_ptr<Node> head_;
    Node* tail_;
    std::atomic<bool> closed_;

    std::mutex head_mutex_;
    std::mutex tail_mutex_;
    std::condition_variable read_cv_;
    std::condition_variable write_cv_;
    std::atomic<size_t> writing_;
};
