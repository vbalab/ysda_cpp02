#include "is_prime.h"

#include <cmath>
#include <algorithm>
#include <ranges>
#include <thread>
#include <vector>
#include <atomic>

bool IsPrime(size_t x) {
    if (x < 2) {
        return false;
    }

    size_t root = static_cast<size_t>(std::sqrt(x));

    std::atomic<bool> prime = true;

    auto worker = [&prime](size_t x, size_t start, size_t end) -> void {
        for (auto i : std::views::iota(start, end)) {
            if (!prime.load(std::memory_order_acquire)) {
                return;
            }

            if (x % i == 0) {
                prime.store(false, std::memory_order_release);
                return;
            }
        }
    };

    size_t left_bound = 2U;
    size_t right_bound = std::min(root + 6, x);

    size_t n_cores = std::max(std::thread::hardware_concurrency(), 6U);
    n_cores = std::min(n_cores, right_bound);

    const std::size_t chunk_size = (right_bound - left_bound) / n_cores;

    std::vector<std::jthread> threads(n_cores);
    for (size_t i = 0; i < n_cores; ++i) {
        size_t start = left_bound + i * chunk_size;
        size_t end = (i == n_cores - 1) ? right_bound : start + chunk_size;

        threads[i] = std::jthread(worker, x, start, end);
    }

    for (std::jthread& thread : threads) {
        thread.join();
    }

    return prime.load();
}
