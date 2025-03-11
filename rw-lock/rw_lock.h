#pragma once

#include <mutex>

class RWLock {
public:
    template <typename F>
    void Read(F func) {
        {
            std::lock_guard<std::mutex> lock_e{entry_mutex_};
            std::lock_guard<std::mutex> lock_r{read_mutex_};

            if (n_readers_++ == 0) {
                write_mutex_.lock();
            }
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
        std::lock_guard<std::mutex> lock_e{entry_mutex_};
        std::lock_guard<std::mutex> lock_w{write_mutex_};

        func();
    }

private:
    void EndRead() {
        std::lock_guard<std::mutex> lock{read_mutex_};

        if (--n_readers_ == 0) {
            write_mutex_.unlock();
        }
    }

    std::mutex read_mutex_;
    std::mutex entry_mutex_;
    std::mutex write_mutex_;
    int32_t n_readers_ = 0;
};
