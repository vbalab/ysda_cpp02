#pragma once

#include <mutex>
#include <atomic>

class RWLock {
public:
    template <typename F>
    void Read(F func) {
        read_.lock();
        if (exception_.load() == 1) {
            global_.lock();
        }
        if (++blocked_readers_ == 1) {
            global_.lock();
        }
        read_.unlock();

        try {
            func();
        } catch (...) {
            exception_.fetch_add(1);
            EndRead();
            exception_.fetch_sub(1);
            throw;
        }

        EndRead();
    }

    template <typename F>
    void Write(F func) {
        std::lock_guard lock{global_};

        func();
    }

private:
    void EndRead() {
        std::lock_guard lock{read_};

        if (--blocked_readers_ == 0) {
            global_.unlock();
        }
    }

    std::mutex read_;
    std::mutex global_;
    int32_t blocked_readers_ = 0;
    std::atomic_int32_t exception_ = 0;
};
