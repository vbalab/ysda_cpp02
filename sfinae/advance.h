#pragma once

#include <cstddef>
#include <iterator>
#include <type_traits>

template <class Iterator, class Category>
struct IsIteratorCategory {
    constexpr static bool kValue =
        std::is_base_of<Category,
                        typename std::iterator_traits<Iterator>::iterator_category>::value;
};

template <class Iterator>
using IsRandomAccessIterator = IsIteratorCategory<Iterator, std::random_access_iterator_tag>;

template <class Iterator>
using IsBidirectionalIterator = IsIteratorCategory<Iterator, std::bidirectional_iterator_tag>;

template <class Iterator>
using IsInputIterator = IsIteratorCategory<Iterator, std::input_iterator_tag>;

template <class Iterator>
using IsOutputIterator = IsIteratorCategory<Iterator, std::output_iterator_tag>;

template <class Iterator>
// resolves by the compiler to `void` when the condition is met.
constexpr typename std::enable_if_t<IsRandomAccessIterator<Iterator>::kValue> Advance(
    Iterator& iterator, ptrdiff_t n) {
    iterator += n;
}

template <class Iterator>
constexpr typename std::enable_if_t<!IsRandomAccessIterator<Iterator>::kValue &&
                                    IsBidirectionalIterator<Iterator>::kValue>
Advance(Iterator& iterator, ptrdiff_t n) {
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

template <class Iterator>
constexpr typename std::enable_if_t<!IsBidirectionalIterator<Iterator>::kValue &&
                                    IsInputIterator<Iterator>::kValue>
Advance(Iterator& iterator, ptrdiff_t n) {
    while (n--) {
        ++iterator;
    }
}

template <class Iterator, class T>
constexpr typename std::enable_if_t<!IsInputIterator<Iterator>::kValue &&
                                    IsOutputIterator<Iterator>::kValue>
Advance(Iterator& it, T value) {
    *it++ = value;
}