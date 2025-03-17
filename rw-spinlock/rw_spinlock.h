#pragma once

#include <atomic>

class RWSpinLock {
public:
    void LockRead() {
        while (write_.load()) {
        }
        read_.fetch_add(1);

        if (write_.load()) {
            read_.fetch_sub(1);
            LockRead();
        }
    }

    void UnlockRead() {
        read_.fetch_sub(1);
    }

    void LockWrite() {
        while (write_.exchange(true)) {
        }
        while (read_.load() > 0) {
        }
    }

    void UnlockWrite() {
        write_.store(false);
    }

private:
    std::atomic<bool> write_ = false;
    std::atomic<size_t> read_ = 0;
};
