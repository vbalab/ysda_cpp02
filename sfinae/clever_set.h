#pragma once

#include <set>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <unordered_set>

// template<typename T>
// struct HasEqualityOperator {
// private:
//     template<typename U, typename = decltype(std::declval<U>() == std::declval<U>())>
//     static constexpr std::true_type Test();

//     template<typename U>
//     static constexpr std::false_type Test();

// public:
//     static constexpr bool kValue = decltype(Test<T>())::value;
// };

// --- BAD APPROACH
// The approach is bad, because it can't reach HasOperator if the Op is error, for example:
// HasLessOperator is never false, it only true, or error, because it can't reach HasOperator if `T`
// has no `<` at the stage of HasOperator<T, decltype(std::declval<T>() < std::declval<T>())>

// template <typename T, typename Op, typename = void>
// struct HasOperator : std::false_type {};

// template <typename T, typename Op>
// struct HasOperator<T, Op, decltype(std::declval<T>() * std::declval<Op>(), void())>
//     : std::true_type {};

// template <typename T>
// using HasEqualityOperator = HasOperator<T, decltype(std::declval<T>() == std::declval<T>())>;

// template <typename T>
// using HasNotEqualityOperator = HasOperator<T, decltype(std::declval<T>() != std::declval<T>())>;

// template <typename T>
// using HasLessOperator = HasOperator<T, decltype(std::declval<T>() < std::declval<T>())>;

// template <typename T>
// using HasGreaterOperator = HasOperator<T, decltype(std::declval<T>() > std::declval<T>())>;

// --- BAD APPROACH

template <class T, typename = void>
struct HasEqualityOperator : std::false_type {};

template <class T>
struct HasEqualityOperator<T, decltype(std::declval<T>() == std::declval<T>(), void())>
    : std::true_type {};

template <class T, typename = void>
struct HasNotEqualityOperator : std::false_type {};

template <class T>
struct HasNotEqualityOperator<T, decltype(std::declval<T>() != std::declval<T>(), void())>
    : std::true_type {};

template <class T, typename = void>
struct HasLessOperator : std::false_type {};

template <class T>
struct HasLessOperator<T, decltype(std::declval<T>() < std::declval<T>(), void())>
    : std::true_type {};

template <class T, typename = void>
struct HasGreaterOperator : std::false_type {};

template <class T>
struct HasGreaterOperator<T, decltype(std::declval<T>() > std::declval<T>(), void())>
    : std::true_type {};

template <typename T, typename = void>
struct IsHashable : std::false_type {};

template <typename T>
struct IsHashable<T, decltype(std::hash<T>{}(std::declval<T>()), void())> : std::true_type {};

template <class T>
using FirstType =
    std::conditional_t<(HasEqualityOperator<T>::value || HasNotEqualityOperator<T>::value) &&
                           IsHashable<T>::value,
                       std::true_type, std::false_type>;

template <class T, typename Data>
class BaseCleverSet {
public:
    bool Insert(const T& value) {
        if (!Find(value)) {
            data_.insert(Eval(value));
            return true;
        }

        return false;
    }

    bool Erase(const T& value) {
        if (Find(value)) {
            data_.erase(Eval(value));
            return true;
        }

        return false;
    }

    bool Find(const T& value) const {
        return data_.find(Eval(value)) != data_.end();
    }

    std::size_t Size() const {
        return data_.size();
    }

private:
    Data data_;

private:
    virtual T Eval(const T& value) const {
        return value;
    }
};

template <class T, typename = void>
class CleverSet {
public:
    bool Insert(const T& value) {
        if (!Find(value)) {
            data_.insert(Eval(value));
            return true;
        }

        return false;
    }

    bool Erase(const T& value) {
        if (Find(value)) {
            data_.erase(Eval(value));
            return true;
        }

        return false;
    }

    bool Find(const T& value) const {
        return data_.find(Eval(value)) != data_.end();
    }

    std::size_t Size() const {
        return data_.size();
    }

private:
    std::unordered_set<uintptr_t> data_;

private:
    uintptr_t Eval(const T& value) const {
        return reinterpret_cast<uintptr_t>(&value);
    }
};

template <class T>
class CleverSet<T, std::enable_if_t<FirstType<T>::value>>
    : public BaseCleverSet<T, std::unordered_set<T>> {};

template <class T>
class CleverSet<T, std::enable_if_t<!FirstType<T>::value && HasLessOperator<T>::value>>
    : public BaseCleverSet<T, std::set<T>> {};

template <class T>
class CleverSet<T, std::enable_if_t<!FirstType<T>::value && !HasLessOperator<T>::value &&
                                    HasGreaterOperator<T>::value>>
    : public BaseCleverSet<T, std::set<T, std::greater<T>>> {};
