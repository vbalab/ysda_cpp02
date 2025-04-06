#pragma once

#include <chrono>
#include <coroutine>
#include <functional>
#include <algorithm>
#include <vector>
#include <thread>

using TimePoint = std::chrono::system_clock::time_point;
using Duration = std::chrono::system_clock::duration;

struct Promise;

class Coroutine {
public:
    using Handle = std::coroutine_handle<Promise>;
    using promise_type = Promise;

    explicit Coroutine(Handle handle) : handle_{handle} {
    }

    Coroutine(const Coroutine&) = delete;
    Coroutine& operator=(const Coroutine&) = delete;

    Coroutine(Coroutine&& other) : handle_{other.handle_} {
        other.handle_ = nullptr;
    }

    Coroutine& operator=(Coroutine&& other) {
        if (this != &other) {
            Clear();

            handle_ = other.handle_;
            other.handle_ = nullptr;
        }

        return *this;
    }

    ~Coroutine() {
        Clear();
    }

    void Resume() const {
        handle_.resume();
    }

    bool Done() const {
        return handle_.done();
    }

    void Clear() {
        if (handle_) {
            handle_.destroy();
            handle_ = nullptr;
        }
    }

    TimePoint GetTimePoint() const;
    bool IsDormant() const;

private:
    Handle handle_;
};

struct Promise {
    Coroutine get_return_object() {
        return Coroutine{Coroutine::Handle::from_promise(*this)};
    }

    std::suspend_always initial_suspend() {
        time_point = std::chrono::system_clock::now();
        dormant = true;
        return {};
    }

    std::suspend_always final_suspend() noexcept {
        return {};
    }

    void unhandled_exception() {
    }

    void return_void() {
    }

    std::suspend_always await_transform(TimePoint tp) {
        dormant = false;
        time_point = tp;
        return {};
    }

    std::suspend_always await_transform(Duration duration) {
        return await_transform(std::chrono::system_clock::now() + duration);
    }

    TimePoint time_point;
    bool dormant;
};

TimePoint Coroutine::GetTimePoint() const {
    return handle_.promise().time_point;
}

bool Coroutine::IsDormant() const {
    return handle_.promise().dormant;
}

class Scheduler {
public:
    template <class... Args>
    void AddTask(auto&& task, Args&&... args) {
        tasks_.push_back(Task{std::move(task(std::forward<Args>(args)...)), order_counter_++});
        std::push_heap(tasks_.begin(), tasks_.end(), TaskComparator());
    }

    bool Step() {
        if (tasks_.empty()) {
            return false;
        }

        std::pop_heap(tasks_.begin(), tasks_.end(), TaskComparator());
        Task task = std::move(tasks_.back());
        tasks_.pop_back();

        if (task.coro.GetTimePoint() > std::chrono::system_clock::now()) {
            std::this_thread::sleep_until(task.coro.GetTimePoint());
        }

        task.coro.Resume();

        if (!task.coro.Done()) {
            tasks_.push_back(std::move(task));
            std::push_heap(tasks_.begin(), tasks_.end(), TaskComparator());
        }

        return true;
    }

    void Run() {
        while (Step()) {
        }
    }

private:
    struct Task {
        Coroutine coro;
        size_t order;
    };

    struct TaskComparator {
        bool operator()(const Task& left, const Task& right) const {
            if (left.coro.IsDormant() && right.coro.IsDormant()) {
                return left.order > right.order;
            }

            if (left.coro.IsDormant() != right.coro.IsDormant()) {
                return !left.coro.IsDormant();
            }

            if (left.coro.GetTimePoint() == right.coro.GetTimePoint()) {
                return left.order > right.order;
            }

            return left.coro.GetTimePoint() > right.coro.GetTimePoint();
        }
    };

    std::vector<Task> tasks_;
    size_t order_counter_ = 0;
};
