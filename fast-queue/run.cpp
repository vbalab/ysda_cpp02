#include "mpmc.h"
#include "runner.h"

#include <atomic>
#include <vector>
#include <memory>
#include <string>
#include <algorithm>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_vector.hpp>
#include <catch2/benchmark/catch_benchmark.hpp>

namespace {

using namespace std::chrono_literals;

void StressEnqueue(uint32_t num_producers) {
    MPMCBoundedQueue<int> queue{1024};
    TimeRunner runner{1us, num_producers};
    for (auto i = 0u; i < num_producers; ++i) {
        runner.Do([&] { queue.Enqueue(0); });
    }
    INFO(std::to_string(num_producers));
    CHECK(runner.Wait() < 10ns);
}

void StressEnqueueDequeue(uint32_t num_producers, uint32_t num_consumers) {
    MPMCBoundedQueue<int> queue{2048};
    TimeRunner runner{1ms, num_producers + num_consumers};
    for (auto _ = 0u; _ < num_producers; ++_) {
        runner.Do([&] { queue.Enqueue(0); });
    }
    for (auto _ = 0u; _ < num_consumers; ++_) {
        runner.Do([&](int x) { queue.Dequeue(x); }, 0);
    }
    INFO(std::to_string(num_producers) + ' ' + std::to_string(num_consumers));
    CHECK(runner.Wait() < 100ns);
}

void CorrectnessEnqueueDequeue(uint32_t num_producers, uint32_t num_consumers) {
    std::vector<int> enqueued(num_producers);
    std::vector<int> dequeued(num_producers);
    MPMCBoundedQueue<int> queue{2048};
    TimeRunner runner{1ms, num_producers + num_consumers};
    for (auto i = 0u; i < num_producers; ++i) {
        auto c = std::make_shared<int>(0);
        auto func = [&, i, c] { *c += queue.Enqueue(i); };
        auto on_exit = [&, i, c] {
            std::atomic_ref<int>{enqueued[i]}.store(*c, std::memory_order_relaxed);
        };
        runner.Do(TaskWithExit{std::move(func), std::move(on_exit)});
    }
    for (auto _ = 0u; _ < num_consumers; ++_) {
        auto counters = std::make_shared<std::vector<int>>(num_producers);
        auto func = [&, counters, &c = *counters] {
            if (int value; queue.Dequeue(value)) {
                ++c[value];
            }
        };
        auto on_exit = [&, counters, &c = *counters] {
            for (auto i = 0u; i < num_producers; ++i) {
                std::atomic_ref<int>{dequeued[i]}.fetch_add(c[i], std::memory_order_relaxed);
            }
        };
        runner.Do(TaskWithExit{std::move(func), std::move(on_exit)});
    }
    INFO(std::to_string(num_producers) + ' ' + std::to_string(num_consumers));
    CHECK(runner.Wait() < 100ns);

    int value;
    while (queue.Dequeue(value)) {
        ++dequeued[value];
    }
    CHECK_THAT(enqueued, Catch::Matchers::Equals(dequeued));
}

void Throughput(uint32_t num_producers, uint32_t num_consumers) {
    MPMCBoundedQueue<int> queue{num_producers};
    std::atomic_flag go;
    std::vector<std::jthread> threads;
    const size_t total = 1'000u;
    const size_t elements_per_producer = total / num_producers;
    const size_t elements_per_consumer = total / num_consumers;
    REQUIRE(elements_per_consumer * num_consumers == total);
    for (auto i = 0u; i < num_producers; ++i) {
        threads.emplace_back([&, i] {
            while (!go.test(std::memory_order_relaxed)) {
            }
            for (auto _ = 0u; _ < elements_per_producer; ++_) {
                while (!queue.Enqueue(i)) {
                }
            }
        });
    }
    for (auto i = 0u; i < num_consumers; ++i) {
        threads.emplace_back([&] {
            while (!go.test(std::memory_order_relaxed)) {
            }
            int value;
            for (auto _ = 0u; _ < elements_per_consumer; ++_) {
                while (!queue.Dequeue(value)) {
                }
            }
        });
    }

    INFO(std::to_string(num_producers) + ' ' + std::to_string(num_consumers));
    go.test_and_set(std::memory_order_release);
    auto now = std::chrono::steady_clock::now();
    threads.clear();
    auto elapsed = std::chrono::steady_clock::now() - now;
    CHECK(elapsed / total < 10us);
}

}  // namespace

TEST_CASE("Stress Enqueue") {
    for (auto num_threads : {1, 2, 4, 8}) {
        StressEnqueue(num_threads);
    }
}

TEST_CASE("Stress Enqueue Dequeue") {
    for (auto num_threads : {1, 2, 4}) {
        StressEnqueueDequeue(num_threads, num_threads);
    }
}

TEST_CASE("Correctness Enqueue Dequeue") {
    for (auto num_threads : {1, 2, 4}) {
        CorrectnessEnqueueDequeue(num_threads, num_threads);
    }
}

TEST_CASE("Single Consumer Throughput") {
    for (auto num_threads : {2, 4, 8}) {
        Throughput(num_threads, 1u);
    }
}

TEST_CASE("Throughput") {
    for (auto num_threads : {2, 4, 8}) {
        Throughput(num_threads, num_threads);
    }
}
