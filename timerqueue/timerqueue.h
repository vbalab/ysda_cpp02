#pragma once

#include <chrono>
#include <queue>
#include <condition_variable>

template <class T>
class TimerQueue {
public:
    struct Timed {
        T value_;
        std::chrono::system_clock::time_point time_;
    };

    template <class... Args>
    void Add(std::chrono::system_clock::time_point at, Args&&... args) {
        std::lock_guard<std::mutex> lock(mutex_);

        pq_.push(Timed{.value_ = T{std::forward<Args>(args)...}, .time_ = at});
        cv_.notify_one();
    }

    T Pop() {
        while (true) {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [&] { return !pq_.empty(); });

            Timed top = std::move(const_cast<Timed&>(pq_.top()));

            if (kNow() >= top.time_) {
                pq_.pop();
                return std::move(top.value_);                
            }
        }
    }

private:
    struct CompareByTime {
        bool operator()(const Timed& a, const Timed& b) const {
            return a.time_ > b.time_;
        }
    };

private:
    std::priority_queue<Timed, std::vector<Timed>, CompareByTime> pq_;
    std::condition_variable cv_;
    std::mutex mutex_;
    static constexpr auto kNow = std::chrono::system_clock::now;
};
