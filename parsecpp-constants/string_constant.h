#pragma once

#include <string_view>

namespace ps {
template <char... S>
struct SString {
private:
    static constexpr size_t kSize = sizeof...(S);
    static constexpr char kData[kSize + 1] = {S..., '\0'};

public:
    static constexpr std::string_view kValue = std::string_view(kData, kSize);

    static constexpr std::string_view operator()() noexcept {
        return kValue;
    }

    static constexpr size_t Size() noexcept {
        return kSize;
    }

    template <typename T>
        requires(!std::is_base_of_v<SString, T>)
    consteval auto operator==(T) const {
        return std::false_type{};
    }

    template <char... Other>
    consteval auto operator==(SString<Other...> other) const {
        return std::bool_constant < kValue == other.kValue > {};
    }

    template <typename T>
        requires(!std::is_base_of_v<SString, T>)
    consteval auto operator!=(T) const {
        return std::true_type{};
    }

    template <char... Other>
    consteval auto operator!=(SString<Other...> other) const {
        return std::bool_constant < kValue != other.kValue > {};
    }

    template <char... Other>
    constexpr auto operator+(SString<Other...>) const {
        return SString<S..., Other...>{};
    }
};

template <char... S, typename T>
    requires(!std::is_base_of_v<SString<S...>, T>)
consteval auto operator==(T, SString<S...>) {
    return std::false_type{};
}

template <char... S, typename T>
    requires(!std::is_base_of_v<SString<S...>, T>)
consteval auto operator!=(T, SString<S...>) {
    return std::true_type{};
}

//??? operator==(...);

//??? operator!=(...);

namespace literals {
__extension__ template <std::same_as<char> CharType, CharType... S>
constexpr SString<S...> operator""_cs() noexcept {
    return SString<S...>{};
}
}  // namespace literals
}  // namespace ps