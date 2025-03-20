#pragma once

#include "advanced_combinators.h"

namespace ps {
namespace operators {
template <CParser P1, CParser P2>
auto operator|(P1, P2) {
    return PChoice<P1, P2>();
}

template <CParser P, CParser... Parsers>
auto operator|(P, PChoice<Parsers...>) {
    return PChoice<P, Parsers...>();
}

template <CParser P, CParser... Parsers>
auto operator|(PChoice<Parsers...>, P) {
    return PChoice<Parsers..., P>();
}

template <CParser P1, CParser P2>
auto operator+(P1, P2) {
    return PSeq<P1, P2>();
}

template <CParser P, CParser... Parsers>
auto operator+(P, PSeq<Parsers...>) {
    return PSeq<P, Parsers...>();
}

template <CParser P, CParser... Parsers>
auto operator+(PSeq<Parsers...>, P) {
    return PSeq<Parsers..., P>();
}
}  // namespace operators
}  // namespace ps
