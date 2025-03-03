#pragma once

#include <cstdint>

constexpr bool CheckPrime(int64_t x) {
    if (x < 2) {
        return false;
    }

    for (int64_t i = 2; i * i <= x; ++i) {
        if (x % i == 0) {
            return false;
        }
    }

    return true;
}

constexpr int64_t NextPrime(int64_t x) {
    return CheckPrime(x) ? x : NextPrime(x + 1);
}
