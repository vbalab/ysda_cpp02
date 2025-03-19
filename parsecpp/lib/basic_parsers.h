#pragma once

#include "types.h"
#include "string_constant.h"

namespace ps {
struct PEof {
    static constexpr ParseResult<Unit> operator()(Input in) {
        if (in.empty()) {
            return Output<Unit>{Unit{}, in};
        }

        return std::unexpected(ParseError{"Expected EOF", in});
    }
};

template <char... C>
    requires(sizeof...(C) > 0)
struct PSomeChar {
    static constexpr ParseResult<char> operator()(Input in) {
        if (in.empty()) {
            return std::unexpected(ParseError{"Unexpected EOF", in});
        }

        for (char c : {C...}) {
            if (in[0] == c) {
                return Output<char>{in[0], in.substr(1)};
            }
        }

        std::string error_message = "Expected one of ";
        ((error_message.push_back(C), error_message.append(" ")), ...);
        error_message += "got ";
        error_message += std::string(1, in[0]);
        return std::unexpected(ParseError{error_message, in});
    }
};

template <char c>
using PChar = PSomeChar<c>;

struct PAnyChar {
    static constexpr ParseResult<char> operator()(Input in) {
        if (in.empty()) {
            return std::unexpected(ParseError{"Unexpected EOF", in});
        }

        return Output<char>{in[0], in.substr(1)};
    }
};

template <char... C>
struct PString {
    PString() = default;

    explicit constexpr PString(SString<C...>) {
    }

    static constexpr ParseResult<std::string_view> operator()(Input in) {
        if (in.empty()) {
            return std::unexpected(ParseError{"Unexpected EOF", in});
        }
        if (in.size() < sizeof...(C)) {
            return std::unexpected(ParseError{"Strings mismatch", in});
        }

        if (in.substr(0, sizeof...(C)) == SString<C...>::kValue) {
            return Output<std::string_view>{SString<C...>::kValue, in.substr(sizeof...(C))};
        }

        return std::unexpected(ParseError{"Strings mismatch", in});
    }
};
}  // namespace ps
