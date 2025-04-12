#pragma once

#include <mutex>
#include <queue>
#include <future>
#include <memory>
#include <chrono>
#include <atomic>
#include <thread>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <exception>
#include <functional>
#include <condition_variable>

using TimePoint = std::chrono::system_clock::time_point;

constexpr TimePoint kMinTimePoint = TimePoint::min();

class Executor;

enum class TaskState { Pending, Submitted, Completed, Failed, Canceled };

inline std::ostream& operator<<(std::ostream& os, TaskState state) {
    switch (state) {
        case TaskState::Pending:
            return os << "Pending";
        case TaskState::Submitted:
            return os << "Submitted";
        case TaskState::Completed:
            return os << "Completed";
        case TaskState::Failed:
            return os << "Failed";
        case TaskState::Canceled:
            return os << "Canceled";
        default:
            return os << "---UNKNOWN---";
    }
}

class Task : public std::enable_shared_from_this<Task> {
    friend Executor;
    friend struct TimeComparator;

public:
    virtual ~Task() {
    }

    virtual void Run() = 0;

    void WrappedRun();

    void AddDependency(std::shared_ptr<Task> dep);

    void AddTrigger(std::shared_ptr<Task> trigger);

    void AddPostAction(std::function<void(std::shared_ptr<Task>)> callback);

    void SetTimeTrigger(std::chrono::system_clock::time_point at);

    bool IsSubmitted();

    bool IsCompleted();

    bool IsFailed();

    bool IsCanceled();

    bool IsFinished();

    std::exception_ptr GetError();

    void Cancel();

    void Wait();

protected:
    TimePoint GetDeadline();

private:
    void SetExecutor(Executor* executor);

    void EnqueueDependentTask(std::shared_ptr<Task> dependent_task,
                              std::unique_lock<std::mutex>& lock);

    void Cancel(std::unique_lock<std::mutex>& lock);

    void FireAfterFinishActions();

    void FireDependencyCallback();

    void FireTriggerCallback();

    void OnFinish(std::unique_lock<std::mutex>& lock);

private:
    Executor* executor_;

    std::mutex state_mutex_;
    std::mutex run_mutex_;
    std::condition_variable cv_;  // run_mutex_

    std::atomic<TaskState> state_ = TaskState::Pending;
    std::exception_ptr error_;

    std::atomic<size_t> n_active_dependencies_ = 0;  // guarded by state_mutex_
    std::vector<std::weak_ptr<Task>> dependencies_;  // guarded by state_mutex_

    std::atomic<bool> triggered_ = false;        // guarded by state_mutex_
    std::vector<std::weak_ptr<Task>> triggers_;  // guarded by state_mutex_

    TimePoint deadline_ = kMinTimePoint;  // guarded by state_mutex_

    std::vector<std::shared_ptr<Task>> dependents_;        // guarded by state_mutex_
    std::vector<std::weak_ptr<Task>> trigger_dependents_;  // guarded by state_mutex_

    std::vector<std::function<void(std::shared_ptr<Task>)>>
        after_finish_actions_;  // guarded by state_mutex_

    TimePoint finish_time_ = kMinTimePoint;  // guarded by run_mutex_
};

// Unbounded blocking multi-producers/multi-consumers (MPMC) queue
template <typename T>
class UnboundedBlockingQueue {
public:
    template <typename U>
    void Push(U&& item);

    std::optional<T> Pop();

    void Close();

    std::size_t Size();

    bool Empty();

private:
    std::queue<T> queue_;  // guarded by mutex_

    std::mutex mutex_;
    std::condition_variable cv_;

    std::atomic<size_t> size_ = 0;
    bool closed_ = false;  // guarded by mutex_
};

template <typename T, class Comparator = std::less<T>>
class UnboundedBlockingHeap {
public:
    template <typename U>
    void Push(U&& item);

    std::optional<T> Pop();

    void Close();

    std::size_t Size();

    bool Empty();

private:
    std::vector<T> heap_;  // guarded by mutex_
    Comparator comp_;

    std::mutex mutex_;
    std::condition_variable cv_;

    std::atomic<size_t> size_ = 0;
    bool closed_ = false;  // guarded by mutex_
};

struct TimeComparator {
    bool operator()(const std::shared_ptr<Task>& left, const std::shared_ptr<Task>& right) {
        return left->GetDeadline() > right->GetDeadline();
    }
};

template <class T>
class Future;

template <class T>
using FuturePtr = std::shared_ptr<Future<T>>;

// Used instead of void in generic code
struct Unit {};

class ThreadPool {
public:
    ThreadPool(uint32_t threads);

    void Submit(std::shared_ptr<Task> task);

    void Stop();

private:
    UnboundedBlockingQueue<std::shared_ptr<Task>> queue_;
    std::vector<std::thread> workers_;
    std::atomic<bool> closed_ = false;
};

class Executor {
    friend Task;

private:
    class TimedThreadRiver {
    public:
        explicit TimedThreadRiver(Executor* executor);

        void Submit(std::shared_ptr<Task> task);

        void Stop();

    private:
        Executor* executor_;

        UnboundedBlockingHeap<std::shared_ptr<Task>, TimeComparator> heap_;
        std::thread worker_;

        std::atomic<bool> closed_ = false;
    };

public:
    Executor(uint32_t threads);

    ~Executor();

    // Non-copyable
    Executor(const Executor&) = delete;
    Executor& operator=(const Executor&) = delete;

    // Non-movable
    Executor(Executor&&) = delete;
    Executor& operator=(Executor&&) = delete;

    void Submit(std::shared_ptr<Task> task);

    void StartShutdown();

    void WaitShutdown();

    template <class T>
    FuturePtr<T> Invoke(std::function<T()> fn) {
        FuturePtr<T> task = std::make_shared<Future<T>>(std::move(fn));

        Submit(task);

        return task;
    }

    template <class Y, class T>
    FuturePtr<Y> Then(FuturePtr<T> input, std::function<Y()> fn) {
        FuturePtr<Y> task = std::make_shared<Future<Y>>(std::move(fn));

        task->AddDependency(input);

        Submit(task);

        return task;
    }

    template <class T>
    FuturePtr<std::vector<T>> WhenAll(std::vector<FuturePtr<T>> all) {
        FuturePtr<std::vector<T>> task = std::make_shared<Future<std::vector<T>>>([all] {
            std::vector<T> results(all.size());

            for (size_t i = 0; i < all.size(); ++i) {
                results[i] = all[i]->Get();
            }

            return results;
        });

        for (auto& dep : all) {
            task->AddDependency(dep);
        }

        task->AddPostAction([all](std::shared_ptr<Task> finished_task) {
            if (finished_task->IsCanceled()) {
                for (auto& dependent : all) {
                    if (!dependent->IsFinished()) {
                        dependent->Cancel();
                    }
                }
            }
        });

        Submit(task);

        return task;
    }

    template <class T>
    FuturePtr<T> WhenFirst(std::vector<FuturePtr<T>> all) {
        auto prom = std::make_shared<std::promise<T>>();
        auto fut = std::make_shared<std::future<T>>(prom->get_future());

        for (auto& trig : all) {
            trig->AddPostAction([prom](std::shared_ptr<Task> finished_task) {
                try {
                    prom->set_value(std::static_pointer_cast<Future<T>>(finished_task)->Get());
                } catch (const std::future_error&) {
                }
            });
        }

        FuturePtr<T> task = std::make_shared<Future<T>>([fut]() -> T { return fut->get(); });

        for (auto& trig : all) {
            task->AddTrigger(trig);
        }

        Submit(task);

        return task;
    }

    template <class T>
    FuturePtr<std::vector<T>> WhenAllBeforeDeadline(
        std::vector<FuturePtr<T>> all, std::chrono::system_clock::time_point deadline) {
        std::shared_ptr<std::vector<T>> results = std::make_shared<std::vector<T>>();

        FuturePtr<std::vector<T>> task =
            std::make_shared<Future<std::vector<T>>>([results] { return *results; });

        std::shared_ptr<std::mutex> mutex = std::make_shared<std::mutex>();

        for (FuturePtr<T>& part : all) {
            part->AddPostAction([results, deadline, mutex](std::shared_ptr<Task> finished_task) {
                if (finished_task->finish_time_ <= deadline) {
                    auto finished_future = std::static_pointer_cast<Future<T>>(finished_task);

                    try {
                        T value = finished_future->Get();
                        std::lock_guard<std::mutex> lock(*mutex);
                        results->push_back(value);
                    } catch (const std::future_error&) {
                    }
                }
            });
        }

        task->SetTimeTrigger(deadline);
        Submit(task);

        return task;
    }

private:
    void Enqueue(std::shared_ptr<Task> task);

    void EnqueueTimed(std::shared_ptr<Task> task);

private:
    ThreadPool ready_pool_;
    TimedThreadRiver timed_tasks_;

    std::atomic<bool> closed_ = false;
};

std::shared_ptr<Executor> MakeThreadPoolExecutor(uint32_t threads);

template <class T>
class Future : public Task {
public:
    Future(std::function<T()> fn) : fn_(std::move(fn)), promise_(), future_(promise_.get_future()) {
    }

    void Run() {
        try {
            promise_.set_value(fn_());
        } catch (...) {
            promise_.set_exception(std::current_exception());
        }
    }

    T Get() {
        return future_.get();
    }

private:
    std::function<T()> fn_;
    std::promise<T> promise_;
    std::future<T> future_;
};
