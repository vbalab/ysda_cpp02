#pragma once

#include <array>
#include <stdexcept>

template <class K, class V, int MaxSize = 8>
class ConstexprMap {
public:
    constexpr V& operator[](const K& key) {
        for (std::size_t i = 0; i < size_; ++i) {
            if (arr_[i].first == key) {
                return arr_[i].second;
            }
        }

        if (size_ == MaxSize) {
            throw std::overflow_error("Max size reached.");
        }

        arr_[size_].first = key;

        return arr_[size_++].second;
    }

    constexpr const V& operator[](const K& key) const {
        return arr_[FindIndex(key)].second;
    }

    constexpr bool Erase(const K& key) {
        if (!Find(key)) {
            return false;
        }

        for (std::size_t i = FindIndex(key); i < size_ - 1; ++i) {
            std::swap(arr_[i], arr_[i + 1]);
        }

        --size_;
        return true;
    }

    constexpr bool Find(const K& key) const {
        for (std::size_t i = 0; i < size_; ++i) {
            if (arr_[i].first == key) {
                return true;
            }
        }

        return false;
    }

    constexpr std::size_t Size() const {
        return size_;
    }

    constexpr std::pair<K, V>& GetByIndex(std::size_t pos) {
        return arr_[pos];
    }

    constexpr const std::pair<K, V>& GetByIndex(std::size_t pos) const {
        return arr_[pos];
    }

private:
    std::array<std::pair<K, V>, MaxSize> arr_;
    std::size_t size_ = 0;

private:
    constexpr std::size_t FindIndex(const K& key) const {
        for (std::size_t i = 0; i < size_; ++i) {
            if (arr_[i].first == key) {
                return i;
            }
        }

        throw std::invalid_argument("No such key.");
    }
};
