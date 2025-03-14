#pragma once

#include <mutex>
#include <queue>
#include <atomic>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <condition_variable>

template <class T>
class BufferedChannel {
public:
    explicit BufferedChannel(uint32_t size) : capacity_(size), closed_(false) {
    }

    // template <typename U>
    // void Send(U&& value) {
    //     if (closed_.load()) {
    //         throw std::runtime_error("Can't send to closed channel.");
    //     }

    //     writing_.fetch_add(1);

    //     std::unique_lock<std::mutex> lock(mutex_);
    //     write_cv_.wait(lock, [&] { return que_.size() < capacity_; });

    //     que_.push(std::forward<U>(value));

    //     writing_.fetch_sub(1);

    //     lock.unlock();
    //     read_cv_.notify_all();
    // }

    void Send(const T& value) {
        if (closed_.load()) {
            throw std::runtime_error("Can't send to closed channel.");
        }

        writing_.fetch_add(1);

        std::unique_lock<std::mutex> lock(mutex_);
        write_cv_.wait(lock, [&] { return que_.size() < capacity_; });

        que_.push(value);

        writing_.fetch_sub(1);

        lock.unlock();
        read_cv_.notify_all();
    }

    void Send(T&& value) {
        if (closed_.load()) {
            throw std::runtime_error("Can't send to closed channel.");
        }

        writing_.fetch_add(1);

        std::unique_lock<std::mutex> lock(mutex_);
        write_cv_.wait(lock, [&] { return que_.size() < capacity_; });

        que_.push(std::forward<T>(value));

        writing_.fetch_sub(1);

        lock.unlock();
        read_cv_.notify_all();
    }

    std::optional<T> Recv() {
        std::unique_lock<std::mutex> lock(mutex_);
        while (que_.empty()) {
            if (closed_.load() && writing_.load() == 0) {
                return std::nullopt;
            }

            read_cv_.wait(lock);
        }

        T value = std::move(que_.front());
        que_.pop();

        lock.unlock();
        write_cv_.notify_all();

        return std::move(value);
    }

    void Close() {
        closed_.store(true);

        read_cv_.notify_all();
    }

private:
    const size_t capacity_;
    std::queue<T> que_;

    std::mutex mutex_;
    std::condition_variable read_cv_;
    std::condition_variable write_cv_;
    std::atomic<size_t> writing_;
    std::atomic<bool> closed_;
};
