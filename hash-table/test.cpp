#include "commons.h"
#include "runner.h"
#include "concurrent_hash_map.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <random>
#include <ranges>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#include <catch2/catch_test_macros.hpp>

static constexpr auto kSeed = 723'834u;

size_t PairHash(const std::pair<int, int>& x) {
    return 17239u * x.first + x.second;
}

TEST_CASE("Constructors") {
    ConcurrentHashMap<int, int> first_table;
    ConcurrentHashMap<std::string, std::string> second_table(5, 16);
    ConcurrentHashMap<int, int64_t> third_table(17);

    ConcurrentHashMap<std::pair<int, int>, int, decltype(&PairHash)> pair_table(PairHash);
    REQUIRE(pair_table.Insert({1, 1}, 2));
    REQUIRE(pair_table.Size() == 1);

    auto lambda = [](const std::pair<int, int>& x) { return PairHash(x); };
    ConcurrentHashMap<std::pair<int, int>, std::string, decltype(lambda)> new_pair_table(100, 1,
                                                                                         lambda);
    REQUIRE(new_pair_table.Insert({1, 2}, "string"));
    REQUIRE(new_pair_table.Size() == 1u);
}

TEST_CASE("Operations") {
    ConcurrentHashMap<int, int> table;
    REQUIRE(table.Insert(3, 1));
    REQUIRE(table.Insert(2, 2));
    REQUIRE_FALSE(table.Insert(2, 1));
    REQUIRE(table.Find(2).second == 2);
    REQUIRE_FALSE(table.Find(5).first);
    REQUIRE(table.Size() == 2);
    table.Insert(5, 5);
    REQUIRE(table.Find(5).second == 5);

    REQUIRE(table.Erase(5));
    REQUIRE(table.Size() == 2);
    auto tmp = table.Find(2);
    REQUIRE(tmp.first);
    auto some_search = table.Find(5);
    REQUIRE_FALSE(some_search.first);

    table.Clear();
    REQUIRE(table.Size() == 0);
    table.Insert(7, 3);
    REQUIRE(table.Find(7) == std::pair{true, 3});
}

TEST_CASE("Constness") {
    ConcurrentHashMap<int, int> table;
    table.Insert(1, 1);
    table.Insert(2, 2);
    table.Insert(3, 3);

    REQUIRE(table.Find(3) == std::pair{true, 3});
    REQUIRE_FALSE(table.Find(4).first);
    REQUIRE(table.At(1) == 1);
    REQUIRE_THROWS_AS(table.At(0), std::out_of_range);
}

TEST_CASE("Clear") {
    ConcurrentHashMap<int, int> table;
    table.Insert(1, 1);
    table.Clear();
    REQUIRE(table.Insert(1, 1));
}

TEST_CASE("Insertions") {
    Tester<true> tester;
    for (auto i = 0; i < 4; ++i) {
        tester.AddTask<QueryType::INSERT>(Random{kSeed + i});
    }
}

TEST_CASE("Collisions") {
    using namespace std::chrono_literals;
    auto start = std::chrono::steady_clock::now();
    ConcurrentHashMap<int, int> map(64, 1);
    auto elapsed = std::chrono::steady_clock::now() - start;
    REQUIRE(elapsed < 150us);
    for (auto k = 0; k < 25'000; ++k) {
        map.Insert(k, k);
    }
    start = std::chrono::steady_clock::now();
    for (auto k = 0; k < 25'000; ++k) {
        REQUIRE(map.Find(k).first);
    }
    elapsed = std::chrono::steady_clock::now() - start;
    REQUIRE(elapsed < 70ms);
}

TEST_CASE("Searching") {
    Tester<true> tester;
    tester.AddTask<QueryType::INSERT>(Random{kSeed - 1});
    tester.AddTask<QueryType::FIND>(Random{kSeed - 2});
    tester.AddTask<QueryType::INSERT>(Increment{-1});
    tester.AddTask<QueryType::FIND>(Increment{0});
}

TEST_CASE("Erasing") {
    Tester tester{1'000};
    tester.AddTask<QueryType::INSERT>(Random{kSeed + 100});
    tester.AddTask<QueryType::INSERT>(Random{kSeed + 200});
    tester.AddTask<QueryType::ERASE>(Random{kSeed + 100});
    tester.AddTask<QueryType::ERASE>(Random{kSeed + 200});
    tester.AddTask<QueryType::INSERT>(Increment{100});
    tester.AddTask<QueryType::ERASE>(Increment{-100});
    tester.AddTask<QueryType::FIND>(Random{19, 100, 200});
    tester.AddTask<QueryType::FIND>(Random{19, 100, 200});
}

TEST_CASE("InsertAndClear") {
    Tester tester{Tester<>::kMaxIterations / 2};
    tester.AddTask<QueryType::INSERT>(Random{kSeed + 17239});
    tester.AddTask<QueryType::CLEAR>(Increment{0});
}

static void MakeQueriesAndCheck(ConcurrentHashMap<int, int>* table, std::unordered_set<int>* set,
                                int index) {
    static constexpr auto kNumIterations = Tester<>::kMaxIterations;
    static constexpr auto kWindow = 100 * static_cast<int>(kNumIterations);
    static std::mutex mutex;
    auto seed = kSeed + (index + 1) * 10;
    Random random{kSeed - (index + 1) * 100, index * kWindow + 1, (index + 1) * kWindow};

    set->reserve(kNumIterations);
    std::vector<int> inserted;
    inserted.reserve(kNumIterations);
    std::mt19937 gen{seed};
    std::uniform_real_distribution<double> dist;

    for (auto i = 0u; i < kNumIterations; ++i) {
        if (auto prob = dist(gen); prob < 0.6) {
            auto value = random();
            inserted.push_back(value);
            table->Insert(value, 1);
            set->insert(value);
        } else if (prob < 0.8 && !inserted.empty()) {
            std::uniform_int_distribution index{0ul, inserted.size() - 1};
            auto value = inserted[index(gen)];
            table->Erase(value);
            set->erase(value);
        } else if (!inserted.empty()) {
            std::uniform_int_distribution index{0ul, inserted.size() - 1};
            auto value = inserted[index(gen)];
            std::lock_guard lock{mutex};
            REQUIRE(table->Find(value).first == set->contains(value));
        }
    }
}

TEST_CASE("OneThreadInteraction") {
    static constexpr auto kThreadsCount = 4;

    ConcurrentHashMap<int, int> table;
    std::vector<std::unordered_set<int>> sets(kThreadsCount);
    std::vector<std::jthread> threads;
    for (auto i = 0; auto& set : sets) {
        threads.emplace_back(MakeQueriesAndCheck, &table, &set, i++);
    }
    threads.clear();

    size_t total_size = 0;
    for (const auto& set : sets) {
        total_size += set.size();
        for (auto x : set) {
            REQUIRE(table.Find(x).first);
        }
    }
    REQUIRE(table.Size() == total_size);
}

TEST_CASE("Clear Consistency") {
    using namespace std::chrono_literals;
    static constexpr auto kMapSize = 100;
    ConcurrentHashMap<int, int> map(kMapSize);
    std::mt19937 rnd(kSeed);
    std::vector<int> elements(kMapSize);
    std::iota(elements.begin(), elements.end(), 0);
    std::atomic_flag full{false};

    const auto fill_map = [&] {
        std::ranges::shuffle(elements, rnd);
        for (auto kv : elements) {
            REQUIRE(map.Insert(kv, kv));
        }
        full.test_and_set(std::memory_order_release);
        full.notify_one();
    };

    const auto clear_map = [&] {
        full.wait(false, std::memory_order_acquire);
        map.Clear();
        full.clear(std::memory_order_release);
        full.notify_one();
    };

    const auto check_map_cleared = [&] {
        std::ranges::shuffle(elements, rnd);
        full.wait(true, std::memory_order_acquire);
        for (auto kv : elements) {
            const auto [found, _] = map.Find(kv);
            REQUIRE(!found);
        }
    };

    Runner runner{5000};
    runner.Do(clear_map);
    runner.Do([&] {
        fill_map();
        check_map_cleared();
    });
}

template <typename Func>
struct Invert {
    Invert(const Func& func) : func(func) {
    }

    template <typename... Args>
    bool operator()(Args&&... args) const {
        return !func(std::forward<Args>(args)...);
    }

    const Func func;
};

void CkeckFollows(const auto& cause, const auto& effect) {
    using namespace std::chrono_literals;
    static constexpr auto kMapSize = 100;
    static ConcurrentHashMap<int, int> map(kMapSize);
    static constexpr auto kElements = std::views::iota(0, kMapSize);
    std::atomic_flag barrier;

    const auto check_relationship = [&](const auto& cause, const auto& effect, const auto& range) {
        for (auto k : range) {
            while (!cause(map, k)) {
            }
            REQUIRE(effect(map, k));
        }
    };

    Runner runner{5000};
    runner.Do([&] {
        for (auto k : kElements) {
            map.Insert(k, k);
        }
        barrier.wait(false, std::memory_order_acquire);
        for (auto k : kElements | std::views::reverse) {
            map.Erase(k);
        }
        barrier.wait(true, std::memory_order_acquire);
    });
    runner.Do([&] {
        check_relationship(cause, effect, kElements);
        barrier.test_and_set(std::memory_order_release);
        barrier.notify_one();
        check_relationship(Invert<decltype(cause)>(cause), Invert<decltype(effect)>(effect),
                           kElements | std::views::reverse);
        barrier.clear(std::memory_order_release);
        barrier.notify_one();
    });
}

TEST_CASE("Insert Erase Consistency") {
    const auto inserted = [](const ConcurrentHashMap<int, int>& map, size_t k) {
        const auto [found, _] = map.Find(k);
        return found;
    };

    const auto size_inc = [](const ConcurrentHashMap<int, int>& map, size_t k) {
        return map.Size() > k;
    };
    CkeckFollows(inserted, size_inc);
    CkeckFollows(size_inc, inserted);
}

void CheckHappensBefore(const auto& setup, const auto& release, const auto& acquire) {
    ConcurrentHashMap<int, int> map(1, 2);
    int shared{0};
    setup(map);

    std::jthread sender([&] {
        shared = 1;
        release(map);
    });

    while (!acquire(map)) {
    }

    CHECK(shared == 1);
}

TEST_CASE("Happens Before") {
    auto noop = [](auto&) {};
    auto insert = [](int key, int value) {
        return [key, value](auto& m) { return m.Insert(key, value); };
    };
    auto erase = [](int key) { return [key](auto& m) { return m.Erase(key); }; };
    auto clear = [](auto& m) { m.Clear(); };
    auto size_eq = [](size_t s) { return [s](auto& m) { return m.Size() == s; }; };
    auto find = [](int key) { return [key](auto& m) { return m.Find(key).first; }; };
    auto not_find = [](int key) { return [key](auto& m) { return !m.Find(key).first; }; };

    SECTION("Insert -hb-> Size") {
        CheckHappensBefore(noop, insert(1, 1), size_eq(1));
    }

    SECTION("Insert -hb-> Erase") {
        CheckHappensBefore(noop, insert(1, 1), erase(1));
    }

    SECTION("Insert -hb-> Find") {
        CheckHappensBefore(noop, insert(1, 1), find(1));
    }

    SECTION("Erase -hb-> Size") {
        CheckHappensBefore(insert(1, 1), erase(1), size_eq(0));
    }

    SECTION("Clear -hb-> Size") {
        CheckHappensBefore(insert(1, 1), clear, size_eq(0));
    }

    SECTION("Erase -hb-> Insert") {
        CheckHappensBefore(insert(1, 1), erase(1), insert(1, 2));
    }

    SECTION("Erase -hb-> Find") {
        CheckHappensBefore(insert(1, 1), erase(1), not_find(1));
    }

    SECTION("Clear -hb-> Find") {
        CheckHappensBefore(insert(1, 1), clear, not_find(1));
    }
}
