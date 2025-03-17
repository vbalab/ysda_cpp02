#pragma once

#include <mutex>
#include <condition_variable>
#include <queue>

class Semaphore {
public:
    explicit Semaphore(int32_t count) : count_{count}, next_free_ticket_(0) {
    }

    void Acquire(auto callback) {
        std::unique_lock lock{mutex_};
        int32_t ticket = next_free_ticket_++;
        queue_.push(ticket);

        cv_.wait(lock, [this, &ticket] {
            if (count_ && ticket == queue_.front()) {
                queue_.pop();
                return true;
            }
            return false;
        });

        callback(count_);
    }

    void Acquire() {
        Acquire([](int32_t& value) { --value; });
    }

    void Release() {
        std::lock_guard lock{mutex_};
        ++count_;
        cv_.notify_all();
    }

private:
    int32_t count_;
    int32_t next_free_ticket_;
    std::queue<int32_t> queue_;
    std::mutex mutex_;
    std::condition_variable cv_;
};
