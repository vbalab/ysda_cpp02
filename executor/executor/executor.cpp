#include "executor.h"

#include <iostream>
#include <mutex>

void Task::AddCallbackToSelf(std::function<void(std::shared_ptr<Task>)> callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);

    callbacks_.push_back(callback);

    if (IsFinished()) {
        FireCallback();
    }
}

void Task::AddCallbackToChild(std::function<void(std::shared_ptr<Task>)> callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);

    child_callbacks_.push_back(callback);

    if (IsFinished()) {
        FireTriggerCallback();
        FireDependencyCallback();
    }
}

void Task::FireCallback() {
    for (auto& callback : callbacks_) {
        callback(shared_from_this());
    }
}

void Task::FireTriggerCallback() {
    for (std::weak_ptr<Task> weak_child : trigger_dependents_) {
        if (std::shared_ptr<Task> child = weak_child.lock()) {

            if (!child->triggered_.exchange(true)) {
                for (auto& callback : child->child_callbacks_) {
                    callback(child);
                }
            }
        }
    }
}
void Task::FireDependencyCallback() {
    for (std::weak_ptr<Task> weak_child : dependents_) {
        if (std::shared_ptr<Task> child = weak_child.lock()) {
            size_t remaining = child->n_active_dependencies_.fetch_sub(1) - 1;

            if (remaining == 0) {
                for (auto& callback : child->child_callbacks_) {
                    callback(child);
                }
            }
        }
    }
}

void Task::OnFinish() {
    std::lock_guard<std::mutex> lock(callback_mutex_);

    FireTriggerCallback();
    FireDependencyCallback();
    FireCallback();
}

void Task::WrappedRun() {
    std::lock_guard<std::mutex> lock(run_mutex_);

    if (IsFinished()) {
        cv_.notify_all();
        return;
    }

    try {
        Run();
        state_.store(TaskState::Completed);
        // std::cerr << "TaskState::Completed\n";
    } catch (...) {
        error_ = std::current_exception();
        state_.store(TaskState::Failed);
        // std::cerr << "TaskState::Failed\n";
    }

    finish_time_ = std::chrono::system_clock::now();

    OnFinish();
    cv_.notify_all();
}

void Task::AddDependency(std::shared_ptr<Task> dep) {
    std::lock_guard<std::mutex> lock(callback_mutex_);

    ++n_active_dependencies_;
    dependencies_.push_back(dep);

    dep->AddDependent(shared_from_this());
}

void Task::AddTrigger(std::shared_ptr<Task> trigger) {
    std::lock_guard<std::mutex> lock(callback_mutex_);

    triggers_.push_back(trigger);

    trigger->AddTriggerDependent(shared_from_this());
}

void Task::AddDependent(std::shared_ptr<Task> child) {
    std::lock_guard<std::mutex> lock(callback_mutex_);

    dependents_.push_back(child);

    if (IsFinished()) {
        FireDependencyCallback();
    }
}

void Task::AddTriggerDependent(std::shared_ptr<Task> child) {
    std::lock_guard<std::mutex> lock(callback_mutex_);

    trigger_dependents_.push_back(child);

    if (IsFinished()) {
        FireTriggerCallback();
    }
}

void Task::SetTimeTrigger(std::chrono::system_clock::time_point at) {
    deadline_ = at;
}

bool Task::IsCompleted() {
    return state_.load() == TaskState::Completed;
}

bool Task::IsFailed() {
    return state_.load() == TaskState::Failed;
}

bool Task::IsCanceled() {
    return state_.load() == TaskState::Canceled;
}

bool Task::IsFinished() {
    return state_.load() != TaskState::Pending;
}

std::exception_ptr Task::GetError() {
    return error_;
}

void Task::Cancel() {
    std::lock_guard<std::mutex> lock(run_mutex_);

    // std::cerr << "Task::Cancel\n";
    state_.store(TaskState::Canceled);

    OnFinish();
    cv_.notify_all();
}

void Task::Wait() {
    std::unique_lock<std::mutex> lock(run_mutex_);
    cv_.wait(lock, [this] { return IsFinished(); });
}

TimePoint Task::GetDeadline() {
    return deadline_;
}

// ---

template <typename T>
template <typename U>
void UnboundedBlockingQueue<T>::Push(U&& item) {
    std::unique_lock lock(mutex_);

    if (closed_) {
        return;
    }

    queue_.push(std::forward<U>(item));
    size_.fetch_add(1);

    cv_.notify_one();
}

template <typename T>
std::optional<T> UnboundedBlockingQueue<T>::Pop() {
    std::unique_lock lock(mutex_);
    cv_.wait(lock, [this] { return !queue_.empty() || closed_; });

    if (closed_ && queue_.empty()) {
        return std::nullopt;
    }

    T item = std::move(queue_.front());
    queue_.pop();
    size_.fetch_sub(1);

    return item;
}

template <typename T>
void UnboundedBlockingQueue<T>::Close() {
    std::lock_guard<std::mutex> lock(mutex_);

    closed_ = true;

    cv_.notify_all();
}

template <typename T>
std::size_t UnboundedBlockingQueue<T>::Size() {
    return size_.load();
}

template <typename T>
bool UnboundedBlockingQueue<T>::Empty() {
    return size_.load() == 0;
}

// ---

ThreadPool::ThreadPool(uint32_t threads) : workers_(threads) {
    for (std::thread& worker : workers_) {
        worker = std::thread([this] {
            while (!closed_.load() || !queue_.Empty()) {
                std::optional<std::weak_ptr<Task>> task_weak = queue_.Pop();

                if (!task_weak.has_value()) {
                    continue;
                }

                if (auto task = task_weak.value().lock()) {
                    task->WrappedRun();
                }
            }
        });
    }
}

void ThreadPool::Submit(std::shared_ptr<Task> task) {

    queue_.Push(task);
}

void ThreadPool::Stop() {
    queue_.Close();
    closed_.store(true);

    for (std::thread& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

// ---

template <typename T, class Comparator>
template <typename U>
void UnboundedBlockingHeap<T, Comparator>::Push(U&& item) {
    std::unique_lock lock(mutex_);

    if (closed_) {
        return;
    }

    heap_.push_back(std::forward<U>(item));
    std::push_heap(heap_.begin(), heap_.end(), comp_);
    size_.fetch_add(1);

    cv_.notify_one();
}

template <typename T, class Comparator>
std::optional<T> UnboundedBlockingHeap<T, Comparator>::Pop() {
    std::unique_lock lock(mutex_);
    cv_.wait(lock, [this] { return !heap_.empty() || closed_; });

    if (closed_ && heap_.empty()) {
        return std::nullopt;
    }

    std::pop_heap(heap_.begin(), heap_.end(), comp_);
    T item = std::move(heap_.back());
    heap_.pop_back();
    size_.fetch_sub(1);

    return item;
}

template <typename T, class Comparator>
void UnboundedBlockingHeap<T, Comparator>::Close() {
    std::lock_guard<std::mutex> lock(mutex_);
    closed_ = true;
    cv_.notify_all();
}

template <typename T, class Comparator>
std::size_t UnboundedBlockingHeap<T, Comparator>::Size() {
    return size_.load();
}

template <typename T, class Comparator>
bool UnboundedBlockingHeap<T, Comparator>::Empty() {
    return size_.load() == 0;
}

// ---

Executor::TimedThreadRiver::TimedThreadRiver(Executor* executor) : executor_(executor) {
    worker_ = std::thread([this] {
        while (!closed_.load() || !heap_.Empty()) {
            std::optional<std::weak_ptr<Task>> task_weak = heap_.Pop();

            if (!task_weak.has_value()) {
                continue;
            }

            if (auto task = task_weak.value().lock()) {
                if (task->GetDeadline() <= std::chrono::system_clock::now()) {
                    executor_->Enqueue(task);
                } else {
                    heap_.Push(task);
                }
            }
            // std::optional<std::shared_ptr<Task>> task = heap_.Pop();

            // if (!task.has_value()) {
            //     continue;
            // }

            // if (task.value()->GetDeadline() <= std::chrono::system_clock::now()) {
            //     executor_->Enqueue(task.value());
            // } else {
            //     heap_.Push(task.value());
            // }
        }
    });
}

void Executor::TimedThreadRiver::Submit(std::shared_ptr<Task> task) {
    heap_.Push(task);
}

void Executor::TimedThreadRiver::Stop() {
    heap_.Close();
    closed_.store(true);

    if (worker_.joinable()) {
        worker_.join();
    }
}

// ---

Executor::Executor(uint32_t threads) : ready_pool_(threads), timed_tasks_(this) {
}

Executor::~Executor() {
    StartShutdown();
    WaitShutdown();
}

void Executor::Enqueue(std::shared_ptr<Task> task) {
    ready_pool_.Submit(task);
}

void Executor::EnqueueTimed(std::shared_ptr<Task> task) {
    timed_tasks_.Submit(task);
}

void Executor::Submit(std::shared_ptr<Task> task) {
    // std::cerr << "Executor::Submit\n";

    task->AddCallbackToChild([this](std::shared_ptr<Task> task) {
        if (!task->IsFinished()) {
            this->Enqueue(task);
        }
    });

    if (closed_) {
        task->Cancel();
        return;
    }

    std::lock_guard<std::mutex> lock(task->callback_mutex_);

    size_t trigs = task->triggers_.size();
    size_t deps = task->dependencies_.size();
    TimePoint tp = task->deadline_;

    if (trigs == 0 && deps == 0 && tp == kMinTimePoint) {
        Enqueue(task);

        return;
    }

    if (tp > kMinTimePoint) {
        EnqueueTimed(task);
    } else if (trigs > 0 && task->triggered_) {
        Enqueue(task);
    } else if (deps > 0 && task->n_active_dependencies_.load() == 0) {
        Enqueue(task);
    }
}

void Executor::StartShutdown() {
    closed_.store(true);
}

void Executor::WaitShutdown() {
    ready_pool_.Stop();
    timed_tasks_.Stop();
}

std::shared_ptr<Executor> MakeThreadPoolExecutor(uint32_t threads) {
    return std::make_shared<Executor>(threads);
}
