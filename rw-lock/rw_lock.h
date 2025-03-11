#pragma once

#include <mutex>
#include <atomic>
#include <condition_variable>

class RWLock {
public:
    template <typename F>
    void Read(F func) {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait(lock, [&] { return !writing_.load(); });

            n_readers_.fetch_add(1);
        }

        try {
            func();
        } catch (...) {
            EndRead();
            throw;
        }

        EndRead();
    }

    template <typename F>
    void Write(F func) {
        writing_.store(true);

        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [&] { return n_readers_.load() == 0; });

        func();

        writing_.store(false);
        cv_.notify_all();
    }

private:
    void EndRead() {
        if (n_readers_.fetch_sub(1) == 1) {
            std::lock_guard<std::mutex> lock(mtx_);
            cv_.notify_all();
        }
    }

    std::condition_variable cv_;
    std::mutex mtx_;
    std::atomic<bool> writing_ = false;
    std::atomic<int32_t> n_readers_ = 0;
};
