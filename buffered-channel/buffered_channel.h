#pragma once

#include <vector>
#include <optional>
#include <mutex>
#include <condition_variable>
#include <stdexcept>
#include <utility>

template <typename T>
class BufferedChannel {
public:
    explicit BufferedChannel(size_t capacity) : capacity_(capacity), buffer_(capacity) {
    }

    template <typename U>
    void Send(U&& value) {
        std::unique_lock<std::mutex> lock(mutex_);

        write_cv_.wait(lock, [this] { return count_ < capacity_ || closed_; });
        if (closed_) {
            throw std::runtime_error("Can't send to closed channel.");
        }

        buffer_[tail_] = std::forward<U>(value);
        tail_ = (tail_ + 1) % capacity_;
        ++count_;

        lock.unlock();

        read_cv_.notify_one();
    }

    std::optional<T> Recv() {
        std::unique_lock<std::mutex> lock(mutex_);

        read_cv_.wait(lock, [this] { return count_ > 0 || closed_; });

        if (count_ == 0 && closed_) {
            return std::nullopt;
        }

        T value = std::move(*buffer_[head_]);
        head_ = (head_ + 1) % capacity_;
        --count_;

        lock.unlock();

        write_cv_.notify_one();

        return value;
    }

    void Close() {
        std::unique_lock<std::mutex> lock(mutex_);
        closed_ = true;
        lock.unlock();

        read_cv_.notify_all();
        write_cv_.notify_all();
    }

private:
    const size_t capacity_;
    std::vector<std::optional<T>> buffer_;
    size_t head_ = 0;
    size_t tail_ = 0;
    size_t count_ = 0;
    bool closed_ = false;

    std::mutex mutex_;
    std::condition_variable read_cv_;
    std::condition_variable write_cv_;
};
