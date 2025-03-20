#pragma once

#include "types.h"
#include "integral_constant.h"

#include <deque>
#include <optional>

namespace ps {
template <CParser Parser>
struct PSkip {
    using OutputType = decltype(std::declval<Parser>()(std::declval<Input>()).value().val);

    PSkip() = default;

    explicit constexpr PSkip(Parser) {
    }

    static constexpr ParseResult<Unit> operator()(Input in) {
        Parser parser = Parser{};
        ParseResult<OutputType> result = parser(in);

        if (result.has_value()) {
            return Output(Unit{}, result->tail);
        }
        return std::unexpected(ParseError{"PSkip failed", in});
    }
};

template <CParser Parser, size_t Min, size_t Max>
    requires(Min <= Max)
struct PMany {
    using OutputType = decltype(std::declval<Parser>()(std::declval<Input>()).value().val);

    PMany() = default;

    constexpr PMany(Parser, SSizet<Min>, SSizet<Max>) {
    }

    static constexpr ParseResult<std::deque<OutputType>> operator()(Input in) {
        if (in.size() < Min) {
            return std::unexpected(ParseError{"`Input` size is less than `Min`", in});
        }

        Parser parser = Parser{};
        std::deque<OutputType> results;

        Input tail = in;
        ParseResult<OutputType> result = parser(in);
        while (result.has_value()) {
            results.push_back(result->val);
            tail = result->tail;

            if (results.size() == Max) {
                break;
            }

            result = parser(tail);
        }

        if (results.size() < Min) {
            return std::unexpected(ParseError{"PMany failed", in});
        }

        return Output(results, tail);
    }
};

template <CParser Parser>
struct PMaybe {
    using OutputType = decltype(std::declval<Parser>()(std::declval<Input>()).value().val);

    PMaybe() = default;

    explicit constexpr PMaybe(Parser) {
    }

    static constexpr ParseResult<std::optional<OutputType>> operator()(Input in) {
        Parser parser = Parser{};
        ParseResult<OutputType> result = parser(in);

        if (result.has_value()) {
            return Output{std::optional<OutputType>{result->val}, result->tail};
        }

        return Output<std::optional<OutputType>>{std::nullopt, in};
    }
};

template <typename Applier, CParser Parser>
struct PApply {
    using OldT = decltype(std::declval<Parser>()(std::declval<Input>()).value().val);
    using NewT =
        std::remove_reference_t<decltype(std::declval<Applier>()(std::declval<OldT>()).value())>;

    PApply() = default;

    constexpr PApply(Applier, Parser) {};

    static constexpr ParseResult<NewT> operator()(Input in) {
        ParseResult<OldT> parsed = Parser{}(in);

        if (!parsed.has_value()) {
            return std::unexpected(ParseError{"PApply failed at parsing stage", in});
        }

        std::expected<NewT, std::string> result = Applier{}(parsed->val);

        if (result.has_value()) {
            return Output<NewT>{result.value(), parsed->tail};
        }

        return std::unexpected(ParseError{"PApply failed at applying stage", in});
    }
};

}  // namespace ps
