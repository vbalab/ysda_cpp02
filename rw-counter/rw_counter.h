#pragma once

#include <atomic>
#include <memory>
#include <vector>
#include <mutex>

class alignas(64) Incrementer {
public:
    void Increment() {
        counter_.fetch_add(1);
    }
    int64_t GetValue() const {
        return counter_.load();
    }

private:
    std::atomic<int64_t> counter_{0};  // 8 bytes
    // [[maybe_unused]] char padding_[64 - sizeof(std::atomic<int64_t>)];  // 56 bytes padding
};

class ReadWriteAtomicCounter {
public:
    std::shared_ptr<Incrementer> GetIncrementer() {
        std::lock_guard<std::mutex> lock(mutex_);

        counters_.push_back(std::make_shared<Incrementer>());

        return counters_.back();
    }

    int64_t GetValue() const {
        std::lock_guard<std::mutex> lock(mutex_);

        int64_t sum = 0;
        for (auto& counter : counters_) {
            sum += counter->GetValue();
        }

        return sum;
    }

private:
    mutable std::mutex mutex_;
    std::vector<std::shared_ptr<Incrementer>> counters_;  // guarded by mutex_
};
