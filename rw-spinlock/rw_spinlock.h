#pragma once

#include <atomic>
#include <thread>

class RWSpinLock {
public:
    void LockRead() {
        while (true) {
            int count = counter_.load();

            if (count < 0) {
                continue;
            }

            if (counter_.compare_exchange_weak(count, count + 1)) {
                break;
            }
            std::this_thread::yield();
        }
    }

    void UnlockRead() {
        counter_.fetch_sub(1);
    }

    void LockWrite() {
        while (true) {
            int expected = 0;
            if (counter_.compare_exchange_weak(expected, -1)) {
                break;
            }
            std::this_thread::yield();
        }
    }

    void UnlockWrite() {
        counter_.store(0);
    }

private:
    // counter_ == -1 indicates a writer; non-negative values indicate number of readers.
    std::atomic<int> counter_{0};
};

// class RWSpinLock {
// public:
//     void LockRead() {
//         while (true) {
//             while (write_.load()) {
//                 std::this_thread::yield();
//             }

//             read_.fetch_add(1);

//             if (!write_.load()) {
//                 return;
//             }

//             read_.fetch_sub(1);

//             std::this_thread::yield();
//         }
//     }

//     void UnlockRead() {
//         read_.fetch_sub(1);
//     }

//     void LockWrite() {
//         while (write_.exchange(true)) {
//             std::this_thread::yield();
//         }
//         while (read_.load() > 0) {
//             std::this_thread::yield();
//         }
//     }

//     void UnlockWrite() {
//         write_.store(false);
//     }

// private:
//     std::atomic<bool> write_ = false;
//     std::atomic<size_t> read_ = 0;
// };

// class RWSpinLock {
// public:
//     void LockRead() {
//         while (true) {
//             uint32_t state = state_.load();

//             if (state & kWriteFlag) {
//                 continue;
//             }

//             if (state_.compare_exchange_weak(state, state + kReaderIncrement)) {
//                 return;
//             }
//         }
//     }

//     void UnlockRead() {
//         state_.fetch_sub(kReaderIncrement);
//     }

//     void LockWrite() {
//         while (true) {
//             uint32_t state = state_.load();

//             if (state & kWriteFlag) {
//                 continue;
//             }

//             if (state_.compare_exchange_weak(state, state | kWriteFlag)) {
//                 break;
//             }
//         }

//         while ((state_.load() & ~kWriteFlag) != 0) {
//         }
//     }

//     void UnlockWrite() {
//         state_.store(0);
//     }

// private:
//     static constexpr uint32_t kWriteFlag = 1u;
//     static constexpr uint32_t kReaderIncrement = 2u;

//     std::atomic<uint32_t> state_ = 0;
// };
