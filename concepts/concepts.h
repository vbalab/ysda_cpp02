#pragma once

#include <variant>
#include <concepts>
#include <iterator>
#include <optional>
#include <type_traits>

template <class P, class T>
concept Predicate = requires(P p, T t) {
    { p(t) } -> std::same_as<bool>;
    // std::convertible_to<bool> is not possible, since it should be explicit `bool`
};

// ---

template <class T>
concept Indexable = (requires(T t, std::size_t index) {
    { t[index] };   // regardless of its return type
} && !std::is_void_v<decltype(std::declval<T>()[std::declval<std::size_t>()])>) || (requires(T t) {
    { t.begin() } -> std::random_access_iterator;
} && requires(T t) {
    { t.end() } -> std::random_access_iterator;
});

// ---

template <class T>
struct IsSerializableToJson : std::false_type {};

template <>
struct IsSerializableToJson<bool> : std::true_type {};

template <class T>
    requires std::is_arithmetic<T>::value
struct IsSerializableToJson<T> : std::true_type {};

template <class T>
concept IsStringLike =
    std::convertible_to<T, std::string> || std::convertible_to<T, std::string_view>;

template <class T>
    requires IsStringLike<T>
struct IsSerializableToJson<T> : std::true_type {};

template <class T>
struct IsSerializableToJson<std::optional<T>> : IsSerializableToJson<T> {};

template <class... Args>
struct IsSerializableToJson<std::variant<Args...>>
    : std::conjunction<IsSerializableToJson<Args>...> {};

// int[N]
template <class T, std::size_t N>
struct IsSerializableToJson<T[N]> : IsSerializableToJson<T> {};

template <typename T>
concept IsPair = std::is_same_v<T, std::pair<typename T::first_type, typename T::second_type>> &&
                 IsStringLike<typename T::first_type>;

// std::vector<int>
template <class T>
    requires std::ranges::range<T> && (!IsStringLike<T>) && (!IsPair<typename T::value_type>)
struct IsSerializableToJson<T> : IsSerializableToJson<typename T::value_type> {};

// std::map<std::string, int>
template <class T>
    requires std::ranges::range<T> && IsPair<typename T::value_type>
struct IsSerializableToJson<T> : IsSerializableToJson<typename T::value_type::second_type> {};

template <class T>
concept SerializableToJson = IsSerializableToJson<T>::value;

// `std::ranges::range_value_t<T>` IS THE SAME AS `typename T::value_type`
