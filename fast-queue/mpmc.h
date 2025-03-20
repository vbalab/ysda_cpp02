#pragma once

#include <vector>
#include <atomic>
#include <thread>

template <class T>
class MPMCBoundedQueue {
public:
    explicit MPMCBoundedQueue(size_t size) : max_size_{size}, container_(size) {

        for (size_t i = 0; i < max_size_; ++i) {
            container_[i].generation.store(i, std::memory_order_relaxed);
        }
    }

    bool Enqueue(const T& value) {
        while (true) {

            size_t tail_index = tail_.load(std::memory_order_relaxed);
            size_t head_index = head_.load(std::memory_order_acquire);

            if (tail_index - head_index >= max_size_) {
                return false;
            }

            Element& element = container_[tail_index % max_size_];
            size_t elem_gen = element.generation.load(std::memory_order_acquire);

            if (elem_gen == tail_index) {
                if (tail_.compare_exchange_weak(tail_index, tail_index + 1,
                                                std::memory_order_acq_rel)) {

                    element.value = value;
                    element.generation.store(tail_index + 1, std::memory_order_release);
                    return true;
                }
            } else {
                std::this_thread::yield();
            }
        }
    }

    bool Dequeue(T& data) {
        while (true) {
            size_t head_index = head_.load(std::memory_order_relaxed);
            size_t tail_index = tail_.load(std::memory_order_acquire);

            if (tail_index == head_index) {
                return false;
            }

            Element& element = container_[head_index % max_size_];
            size_t elem_gen = element.generation.load(std::memory_order_acquire);

            if (elem_gen == head_index + 1) {
                if (head_.compare_exchange_weak(head_index, head_index + 1,
                                                std::memory_order_acq_rel)) {
                    data = element.value;

                    element.generation.store(head_index + max_size_, std::memory_order_release);
                    return true;
                }
            } else {
                std::this_thread::yield();
            }
        }
    }

private:
    struct Element {
        std::atomic<size_t> generation{0};
        T value;
    };

    const size_t max_size_;
    std::vector<Element> container_;
    std::atomic<size_t> head_{0};
    std::atomic<size_t> tail_{0};
};
