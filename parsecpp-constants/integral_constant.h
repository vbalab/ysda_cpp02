#pragma once

#include <cstddef>
#include <type_traits>

namespace ps {
template <size_t N>
struct SSizet {
    static constexpr size_t kValue = N;

    template <typename T>
        requires(!std::is_base_of_v<SSizet, T>)
    consteval auto operator==(T) const {
        return std::false_type{};
    }

    template <size_t Other>
    consteval auto operator==(SSizet<Other>) const {
        return std::bool_constant < kValue == Other > {};
    }

    template <typename T>
        requires(!std::is_base_of_v<SSizet, T>)
    consteval auto operator!=(T) const {
        return std::true_type{};
    }

    template <size_t Other>
    consteval auto operator!=(SSizet<Other>) const {
        return std::bool_constant < kValue != Other > {};
    }

    template <size_t Other>
    consteval auto operator<(SSizet<Other>) const {
        constexpr bool kResult = kValue < Other;
        return std::bool_constant<kResult>{};
    }

    template <size_t Other>
    consteval auto operator>(SSizet<Other>) const {
        constexpr bool kResult = kValue > Other;
        return std::bool_constant<kResult>{};
    }

    template <size_t Other>
    consteval auto operator+(SSizet<Other>) const {
        return SSizet<kValue + Other>{};
    }

    template <size_t Other>
    consteval auto operator-(SSizet<Other>) const {
        return SSizet<kValue - Other>{};
    }

    template <size_t Other>
    consteval auto operator*(SSizet<Other>) const {
        return SSizet<kValue * Other>{};
    }

    template <size_t Other>
    consteval auto operator/(SSizet<Other>) const {
        return SSizet<kValue / Other>{};
    }
};

template <size_t N, typename T>
    requires(!std::is_base_of_v<SSizet<N>, T>)
consteval auto operator==(T, SSizet<N>) {
    return std::false_type{};
}

template <size_t N, typename T>
    requires(!std::is_base_of_v<SSizet<N>, T>)
consteval auto operator!=(T, SSizet<N>) {
    return std::true_type{};
}

template <char... C>
consteval std::size_t CharToNumber() {
    std::size_t result = 0;
    ((result = result * 10 + (C - '0')), ...);  // left fold expression
    return result;
}

namespace literals {
template <char... C>
consteval auto operator""_const() {
    return SSizet<CharToNumber<C...>()>{};
}
}  // namespace literals
}  // namespace ps
