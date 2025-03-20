#pragma once

#include <cassert>
#include <atomic>
#include <vector>
#include <expected>

template <class T>
class MPMCBoundedQueue {
public:
    explicit MPMCBoundedQueue(size_t capacity) : capacity_{capacity}, buffer_(capacity) {
        assert(capacity_ % 2 == 0);

        for (size_t i = 0; i < capacity_; ++i) {
            buffer_[i].gen.store(i);
        }
    }

    bool Enqueue(const T& value) {
        while (true) {
            size_t tail = tail_.load();

            if (tail - head_.load() == capacity_) {
                break;
            }

            if (buffer_[tail % capacity_].gen.compare_exchange_weak(tail, tail + 1)) {
                buffer_[tail % capacity_].val = value;
                tail_.fetch_add(1);

                return true;
            }
        }

        return false;
    }

    bool Dequeue(T& data) {
        while (true) {
            size_t head = head_.load();

            if (head == tail_.load()) {
                break;
            }

            if (buffer_[head % capacity_].gen.compare_exchange_weak(head + 1, head + capacity_)) {
                data = buffer_[head % capacity_].val;
                head_.fetch_add(1);

                return true;
            }
        }

        return false;
    }

private:
    struct Elem {
        T val;
        std::atomic<std::size_t> gen;
    };

    const std::size_t capacity_;
    std::vector<Elem> buffer_;
    std::atomic<size_t> head_{0};
    std::atomic<size_t> tail_{0};
};
