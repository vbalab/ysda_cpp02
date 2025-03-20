#pragma once

#include <atomic>
#include <vector>
#include <thread>
#include <cassert>

template <class T>
class MPMCBoundedQueue {
public:
    explicit MPMCBoundedQueue(size_t capacity) : capacity_{capacity}, buffer_(capacity) {
        assert(capacity_ % 2 == 0);

        for (size_t i = 0; i < capacity_; ++i) {
            buffer_[i].gen.store(i, std::memory_order_relaxed);
        }
    }

    bool Enqueue(const T& value) {
        while (true) {
            size_t head = head_.load(std::memory_order_relaxed);
            size_t tail = tail_.load(std::memory_order_acquire);

            if (tail - head == capacity_) {
                return false;
            }

            auto& cell = buffer_[tail % capacity_];
            size_t expected = tail;

            if (cell.gen.compare_exchange_weak(expected, tail + 1, std::memory_order_acq_rel,
                                               std::memory_order_relaxed)) {
                cell.val = value;
                tail_.fetch_add(1, std::memory_order_release);
                return true;
            }

            std::this_thread::yield();
        }
    }

    bool Dequeue(T& data) {
        while (true) {
            size_t head = head_.load(std::memory_order_relaxed);
            size_t tail = tail_.load(std::memory_order_acquire);

            if (head == tail) {
                return false;
            }

            auto& cell = buffer_[head % capacity_];
            size_t expected = head + 1;

            if (cell.gen.compare_exchange_weak(expected, head + capacity_,
                                               std::memory_order_acq_rel,
                                               std::memory_order_relaxed)) {
                data = cell.val;
                head_.fetch_add(1, std::memory_order_release);
                return true;
            }

            std::this_thread::yield();
        }
    }

private:
    struct Elem {
        T val;
        std::atomic<std::size_t> gen;
    };

    const std::size_t capacity_;
    std::vector<Elem> buffer_;
    alignas(64) std::atomic<size_t> head_{0};
    alignas(64) std::atomic<size_t> tail_{0};
};
