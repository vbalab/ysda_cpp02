#include "executor.h"
#include <memory>

void Task::SetExecutor(Executor* executor) {
    executor_ = executor;
}

void Task::EnqueueDependentTask(std::shared_ptr<Task> dependent_task) {
    if (dependent_task->IsSubmitted()) {
        // if segfault -> do try and then task->executor_->Enqueue(task);
        executor_->Enqueue(dependent_task);
    }
}

void Task::FireAfterFinishActions() {
    for (auto& action : after_finish_actions_) {
        action(shared_from_this());
    }
}

void Task::FireDependencyCallback() {
    for (std::weak_ptr<Task> weak_dependent : dependents_) {
        if (std::shared_ptr<Task> dependent = weak_dependent.lock()) {
            size_t remaining = dependent->n_active_dependencies_.fetch_sub(1) - 1;

            if (remaining == 0) {
                dependent->EnqueueDependentTask(dependent);
            }
        }
    }
}

void Task::FireTriggerCallback() {
    for (std::weak_ptr<Task> weak_dependent : trigger_dependents_) {
        if (std::shared_ptr<Task> dependent = weak_dependent.lock()) {
            std::unique_lock<std::mutex> lock(dependent->state_mutex_);

            if (!dependent->triggered_.exchange(true)) {
                dependent->EnqueueDependentTask(dependent);
            }
        }
    }
}

void Task::AddDependency(std::shared_ptr<Task> dependency) {
    std::scoped_lock lock(dependency->state_mutex_, state_mutex_);

    n_active_dependencies_.fetch_add(1);
    dependencies_.push_back(dependency);

    if (dependency->IsFinished()) {
        size_t remaining = n_active_dependencies_.fetch_sub(1) - 1;

        if (remaining == 0) {
            EnqueueDependentTask(shared_from_this());
        }
    } else {
        dependency->dependents_.push_back(shared_from_this());
    }
}

void Task::AddTrigger(std::shared_ptr<Task> trigger) {
    std::scoped_lock lock(trigger->state_mutex_, state_mutex_);

    triggers_.push_back(trigger);

    if (trigger->IsFinished()) {
        if (!triggered_.exchange(true)) {
            EnqueueDependentTask(shared_from_this());
        }
    } else {
        trigger->trigger_dependents_.push_back(shared_from_this());
    }
}

void Task::AddPostAction(std::function<void(std::shared_ptr<Task>)> action) {
    std::unique_lock<std::mutex> lock(state_mutex_);

    if (IsFinished()) {
        action(shared_from_this());
    } else {
        after_finish_actions_.push_back(action);
    }
}

void Task::SetTimeTrigger(std::chrono::system_clock::time_point at) {
    deadline_ = at;
}

void Task::OnFinish(std::unique_lock<std::mutex>&) {
    FireTriggerCallback();
    FireDependencyCallback();
    FireAfterFinishActions();

    cv_.notify_all();
}

void Task::WrappedRun() {
    {
        std::lock_guard<std::mutex> lock(run_mutex_);

        if (IsFinished()) {
            // std::cerr << "Went on Task::WrappedRun(), but already Task::Finished\n";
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
    }

    std::unique_lock<std::mutex> state_lock(state_mutex_);
    OnFinish(state_lock);
}

bool Task::IsSubmitted() {
    return state_.load() == TaskState::Submitted;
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
    return IsCompleted() || IsCanceled() || IsFailed();
}

std::exception_ptr Task::GetError() {
    return error_;
}

void Task::Cancel() {
    std::unique_lock<std::mutex> lock(state_mutex_);

    // std::cerr << "Task::Canceled\n";
    state_.store(TaskState::Canceled);

    OnFinish(lock);
}

void Task::Cancel(std::unique_lock<std::mutex>& lock) {
    state_.store(TaskState::Canceled);

    OnFinish(lock);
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
    std::lock_guard lock(mutex_);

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
                std::optional<std::shared_ptr<Task>> task = queue_.Pop();

                if (!task.has_value()) {
                    continue;
                }

                task.value()->WrappedRun();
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
            std::optional<std::shared_ptr<Task>> task = heap_.Pop();

            if (!task.has_value()) {
                continue;
            }

            if (task.value()->GetDeadline() <= std::chrono::system_clock::now()) {
                executor_->Enqueue(task.value());
            } else {
                heap_.Push(task.value());
            }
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
    std::unique_lock<std::mutex> lock(task->state_mutex_);

    if (task->IsFinished()) {
        return;
    }

    task->SetExecutor(this);
    // Mark the task as submitted regardless.
    task->state_.store(TaskState::Submitted);

    if (closed_) {
        task->Cancel(lock);
        return;
    }

    // Recompute dependency state if there are dependencies.
    if (!task->dependencies_.empty()) {
        size_t unresolved = 0;
        for (auto& dep_weak : task->dependencies_) {
            if (auto dep = dep_weak.lock()) {
                if (!dep->IsFinished()) {
                    ++unresolved;
                }
            }
        }
        task->n_active_dependencies_.store(unresolved);

        // If all dependencies are already finished then we can run right away.
        if (unresolved == 0) {
            // In case there is also a time trigger, we respect that.
            if (task->deadline_ > kMinTimePoint) {
                EnqueueTimed(task);
            } else {
                Enqueue(task);
            }
            return;
        }
    } else if (!task->triggers_.empty()) {
        // If triggers exist, run only if already triggered.
        if (task->triggered_.load()) {
            if (task->deadline_ > kMinTimePoint) {
                EnqueueTimed(task);
            } else {
                Enqueue(task);
            }
            return;
        }
    } else {
        // No dependencies/triggers: ready to run immediately.
        if (task->deadline_ > kMinTimePoint) {
            EnqueueTimed(task);
        } else {
            Enqueue(task);
        }
        return;
    }

    // Otherwise, the task remains in the "awaiting" state.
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
