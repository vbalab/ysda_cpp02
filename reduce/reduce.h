#pragma once

#include <vector>
#include <thread>
#include <numeric>
#include <iterator>

// template <std::random_access_iterator Iterator, class T>
// T Reduce(Iterator first, Iterator last, const T& init, auto func) {
//     return std::reduce(first, last, init, func);
// }

template <class T, std::random_access_iterator Iterator, class F>
T ReduceHelper(Iterator first, Iterator last, size_t step, F func) {
    T result = *first;
    Iterator mid = first + step;

    while (mid < last) {
        result = func(result, *mid);
        mid += step;
    }

    return result;
}

template <std::random_access_iterator Iterator, class T, class F>
T Reduce(Iterator first, Iterator last, const T& init, F func) {
    const size_t n_cores = std::max(std::thread::hardware_concurrency(), 2U);
    const size_t len = std::distance(first, last);
    const size_t step = std::min(n_cores, len);

    std::vector<std::jthread> threads(step);
    std::vector<T> results(step);

    for (size_t i = 0; i < step; ++i) {
        threads[i] =
            std::jthread([&, i] { results[i] = ReduceHelper<T>(first + i, last, step, func); });
    }

    for (std::jthread& thread : threads) {
        thread.join();
    }

    return std::reduce(results.begin(), results.end(), init, func);
}
