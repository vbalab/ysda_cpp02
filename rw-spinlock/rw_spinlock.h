#pragma once

#include <atomic>

class RWSpinLock {
public:
    void LockRead() {
        while (true) {

            while (write_.load(std::memory_order_acquire)) {
            }

            read_.fetch_add(1, std::memory_order_relaxed);

            if (!write_.load(std::memory_order_acquire)) {
                return;
            }

            read_.fetch_sub(1, std::memory_order_relaxed);
        }
    }

    void UnlockRead() {
        read_.fetch_sub(1, std::memory_order_release);
    }

    void LockWrite() {
        while (write_.exchange(true, std::memory_order_acquire)) {
        }
        while (read_.load(std::memory_order_acquire) > 0) {
        }
    }

    void UnlockWrite() {
        write_.store(false, std::memory_order_release);
    }

private:
    std::atomic<bool> write_ = false;
    std::atomic<size_t> read_ = 0;
};
