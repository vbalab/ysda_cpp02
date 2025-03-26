#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_set>
#include <vector>
#include <algorithm>

thread_local std::atomic<void*> hazard_ptr{nullptr};

static std::mutex threads_lock;
static std::unordered_set<std::atomic<void*>*> hazard_ptrs;

struct RetiredPtr {
    void* ptr;
    std::function<void()> deleter;

    RetiredPtr* next;
};

static std::atomic<RetiredPtr*> free_list{nullptr};
static std::atomic<size_t> free_list_size{0};

constexpr size_t kK = 100;

static std::mutex scan_mutex;

void ScanFreeList() {
    free_list_size.store(0);

    if (!scan_mutex.try_lock()) {
        return;
    }

    RetiredPtr* retired = free_list.exchange(nullptr);

    std::vector<void*> hazards;

    {
        std::lock_guard<std::mutex> lock(threads_lock);
        for (auto hp : hazard_ptrs) {
            void* h = hp->load();
            if (h != nullptr) {
                hazards.push_back(h);
            }
        }
    }

    std::sort(hazards.begin(), hazards.end());

    RetiredPtr* current = retired;
    RetiredPtr* survivors = nullptr;

    while (current) {
        RetiredPtr* next = current->next;
        if (std::binary_search(hazards.begin(), hazards.end(), current->ptr)) {
            current->next = survivors;
            survivors = current;
        } else {
            current->deleter();
            delete current;
        }
        current = next;
    }

    if (survivors) {
        RetiredPtr* old_head = free_list.load();
        RetiredPtr* tail = survivors;
        while (tail->next) {
            tail = tail->next;
        }
        tail->next = old_head;
        while (!free_list.compare_exchange_weak(old_head, survivors)) {
            tail->next = old_head;
        }
    }

    scan_mutex.unlock();
}

void RegisterThread() {
    std::lock_guard<std::mutex> lock(threads_lock);
    hazard_ptrs.insert(&hazard_ptr);
}

void UnregisterThread() {
    {
        std::lock_guard<std::mutex> lock(threads_lock);
        hazard_ptrs.erase(&hazard_ptr);
    }

    hazard_ptr.store(nullptr);
    bool do_final_scan = false;

    {
        std::lock_guard<std::mutex> lock(threads_lock);
        do_final_scan = hazard_ptrs.empty();
    }

    if (do_final_scan) {
        while (free_list.load() != nullptr) {
            ScanFreeList();
        }
    }
}

template <class T>
T* Acquire(std::atomic<T*>* ptr) {
    T* p = ptr->load();

    while (true) {
        hazard_ptr.store(p);
        T* q = ptr->load();
        if (p == q) {
            return p;
        }
        p = q;
    }
}

inline void Release() {
    hazard_ptr.store(nullptr);
}

template <class T, class Deleter = std::default_delete<T>>
void Retire(T* value, Deleter deleter = {}) {
    auto* node = new RetiredPtr;

    node->ptr = static_cast<void*>(value);
    node->deleter = [value, deleter]() { deleter(value); };
    node->next = free_list.load();

    while (!free_list.compare_exchange_weak(node->next, node)) {
    }

    free_list_size.fetch_add(1);

    if (free_list_size.load() >= kK) {
        ScanFreeList();
    }
}
