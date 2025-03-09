#pragma once

#include <vector>
#include <thread>
#include <numeric>
#include <iterator>

// template <std::random_access_iterator Iterator, class T>
// T Reduce(Iterator first, Iterator last, const T& init, auto func) {
//     return std::reduce(first, last, init, func);
// }

// template <class T, std::random_access_iterator Iterator, class F>
// T ReduceHelper(Iterator first, Iterator last, size_t step, F func) {
//     T result = *first;
//     Iterator mid = first + step;

//     while (mid < last) {
//         result = func(result, *mid);
//         mid += step;
//     }

//     return result;
// }

// auto worker = [&](size_t ind) {
//     results[ind] = ReduceHelper<T>(first + ind, last, step, func);
// };

template <std::random_access_iterator Iterator, class T, class F>
T Reduce(Iterator first, Iterator last, const T& init, F func) {
    const size_t len = std::distance(first, last);
    size_t n_cores = std::max(std::thread::hardware_concurrency(), 8U);
    n_cores = std::min(n_cores, len);

    std::vector<T> results(n_cores);

    const std::size_t chunk_size = len / n_cores;

    auto worker = [&](std::size_t ind) {
        Iterator start = first + ind * chunk_size;
        Iterator end = (ind == n_cores - 1) ? last : start + chunk_size;

        T result = *start;
        // ++start;
        // while (start < end) {
        //     result = func(result, *start);
        //     ++start;
        // }

        results[ind] = std::reduce(++start, end, result, func);
    };

    std::vector<std::jthread> threads(n_cores);
    for (size_t i = 0; i < n_cores; ++i) {
        threads[i] = std::jthread(worker, i);
    }

    for (std::jthread& thread : threads) {
        thread.join();
    }

    return std::reduce(results.begin(), results.end(), init, func);
}
