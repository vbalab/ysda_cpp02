#pragma once

#include "constexpr_map.h"
#include <type_traits>
#include <utility>

template <class K, class V, int S>
constexpr auto Sort(ConstexprMap<K, V, S> map) {
    auto new_map = map;
    std::size_t size = new_map.Size();

    for (std::size_t i = 0; i < size - 1; ++i) {
        for (std::size_t j = 0; j < size - 1 - i; ++j) {
            if constexpr (std::is_integral_v<K>) {
                if (new_map.GetByIndex(j).first < new_map.GetByIndex(j + 1).first) {
                    std::swap(new_map.GetByIndex(j), new_map.GetByIndex(j + 1));
                }
            } else {
                if (new_map.GetByIndex(j).first > new_map.GetByIndex(j + 1).first) {
                    std::swap(new_map.GetByIndex(j), new_map.GetByIndex(j + 1));
                }
            }
        }
    }

    return new_map;
}
