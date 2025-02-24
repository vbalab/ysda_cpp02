#pragma once

#include <cstddef>
#include <iterator>
#include <type_traits>

template <class It, class Category>
struct IsIteratorCategory {
    constexpr static bool kValue =
        std::is_base_of<Category, typename std::iterator_traits<It>::iterator_category>::value;
};

template <class It>
using IsRandomAccessIterator = IsIteratorCategory<It, std::random_access_iterator_tag>;

template <class It>
using IsBidirectionalIterator = IsIteratorCategory<It, std::bidirectional_iterator_tag>;

template <class It>
using IsInputIterator = IsIteratorCategory<It, std::input_iterator_tag>;

template <class It>
using IsOutputIterator = IsIteratorCategory<It, std::output_iterator_tag>;

template <class It>
constexpr typename std::enable_if_t<IsRandomAccessIterator<It>::kValue> Advance(It& iterator,
                                                                                ptrdiff_t n) {
    iterator += n;
}

template <class It>
constexpr typename std::enable_if_t<!IsRandomAccessIterator<It>::kValue &&
                                    IsBidirectionalIterator<It>::kValue>
Advance(It& iterator, ptrdiff_t n) {
    if (n > 0) {
        while (n-- > 0) {
            ++iterator;
        }
    } else {
        while (n++ < 0) {
            --iterator;
        }
    }
}

template <class It>
constexpr
    typename std::enable_if_t<!IsBidirectionalIterator<It>::kValue && IsInputIterator<It>::kValue>
    Advance(It& iterator, ptrdiff_t n) {
    while (n--) {
        ++iterator;
    }
}

template <class It, class T>
constexpr typename std::enable_if_t<IsOutputIterator<It>::kValue> Advance(It& it, T value) {
    *it++ = value;
}
