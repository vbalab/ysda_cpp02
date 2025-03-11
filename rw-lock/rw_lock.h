#pragma once

#include <mutex>
#include <atomic>
#include <condition_variable>

class RWLock {
public:
    template <typename F>
    void Read(F func) {
        {
            std::unique_lock<std::mutex> lock(write_mtx_);
    
            while (writing_.load()) {
                cv_.wait(lock);
            }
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
        std::lock_guard<std::mutex> lock(write_mtx_);
        while (n_readers_.load() > 0) {
        }

        func();

        writing_.store(false);
        cv_.notify_all();
    }

private:
    void EndRead() {
        n_readers_.fetch_sub(1);
    }

    std::condition_variable cv_;
    std::mutex write_mtx_;
    std::atomic<bool> writing_ = false;
    std::atomic<int32_t> n_readers_ = 0;
};