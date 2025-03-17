#include <atomic>
#include <immintrin.h>  // For _mm_pause()

class RWSpinLock {
public:
    // Readers acquire the lock by incrementing the counter.
    void LockRead() {
        while (true) {
            int count = counter_.load();
            // If a writer holds the lock (counter is negative), spin.
            if (count < 0) {
                continue;
            }
            // Attempt to increment the counter.
            if (counter_.compare_exchange_weak(count, count + 1)) {
                break;
            }
        }
    }

    void UnlockRead() {
        counter_.fetch_sub(1);
    }

    // Writer acquires the lock only if counter is 0.
    void LockWrite() {
        while (true) {
            int expected = 0;
            if (counter_.compare_exchange_weak(expected, -1)) {
                break;
            }
        }
    }

    void UnlockWrite() {
        counter_.store(0);
    }

private:
    // counter_ == -1 indicates a writer; non-negative values indicate number of readers.
    std::atomic<int> counter_{0};
};
