#pragma once

#include <cstdint>

constexpr int64_t PowMod(int64_t a, int64_t b, int64_t mod) {
    return (b == 0) ? 1 : a * PowMod(a, b - 1, mod) % mod;
}

constexpr int64_t Hash(const char* s, int64_t p, int64_t mod, int64_t i = 0) {
    return (s[0] == '\0') ? 0 : (s[0] * PowMod(p, i, mod) + Hash(s + 1, p, mod, i + 1)) % mod;
}
