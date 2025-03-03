#pragma once

template <bool Cond, typename T, typename F>
struct Conditional {
    typedef T Type;
};

template <typename T, typename F>
struct Conditional<false, T, F> {
    typedef F Type;
};

template <int X>
struct Wrap {
    static const int kValue = X;
};

template <int N, int L, int R>
struct BinSearch {
    static const int kM = L + (R - L) / 2;

    static const int kValue =
        Conditional<L == R, Wrap<L>,
                    typename Conditional<kM * kM >= N, BinSearch<N, L, kM>,
                                         BinSearch<N, kM + 1, R> >::Type>::Type::kValue;
};

template <int N>
struct Sqrt {
    static const int kValue = BinSearch<N, 0, 65536>::kValue;
};
