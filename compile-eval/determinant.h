#pragma once

#include <array>
#include <cstdint>
#include <utility>

template <std::size_t N>
using Arr = std::array<std::array<int64_t, N>, N>;

/*
this approach doesn't work, because of `submat[r][c] = a[i][j];` since std::array is read-only in
compile time in C++14.
Idea: Instead of looping over all rows and skipping row, it directly generates the new rows at
compile time.
*/
// template <std::size_t N>
// constexpr Arr<N - 1> GetSubMatrix(const Arr<N>& a, std::size_t row, std::size_t col) {

//     Arr<N - 1> submat{};

//     std::size_t r = 0;
//     std::size_t c = 0;
//     for (std::size_t i = 0; i < N; ++i) {
//         if (i == row) {
//             continue;
//         }

//         c = 0;
//         for (std::size_t j = 0; j < N; ++j) {
//             if (j == col) {
//                 continue;
//             }

//             submat[r][c] = a[i][j];

//             ++c;
//         }
//         ++r;
//     }

//     return submat;
// }

template <std::size_t N, std::size_t... J>
constexpr std::array<int64_t, N - 1> GetSubRowImpl(const std::array<int64_t, N>& row,
                                                   std::size_t col, std::index_sequence<J...>) {
    return {((J < col) ? row[J] : row[J + 1])...};
}

template <std::size_t N>
constexpr std::array<int64_t, N - 1> GetSubRow(const std::array<int64_t, N>& row, std::size_t col) {
    return GetSubRowImpl(row, col, std::make_index_sequence<N - 1>{});
}

template <std::size_t N, std::size_t... I>
constexpr Arr<N - 1> GetSubMatrixImpl(const Arr<N>& a, std::size_t row, std::size_t col,
                                      std::index_sequence<I...>) {
    return {((I < row) ? GetSubRow(a[I], col) : GetSubRow(a[I + 1], col))...};
}

template <std::size_t N>
constexpr Arr<N - 1> GetSubMatrix(const Arr<N>& a, std::size_t row, std::size_t col) {
    return GetSubMatrixImpl(a, row, col, std::make_index_sequence<N - 1>{});
}

template <std::size_t N>
constexpr int64_t Determinant(const Arr<N>& a) {
    int64_t det = 0;
    for (std::size_t j = 0; j < N; ++j) {
        int64_t sign = (j % 2 == 0) ? 1 : -1;
        det += sign * a[0][j] * Determinant(GetSubMatrix(a, 0, j));
    }
    return det;
}

template <>
constexpr int64_t Determinant<1>(const Arr<1>& a) {
    return a[0][0];
}
