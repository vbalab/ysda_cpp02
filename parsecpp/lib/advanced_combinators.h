#pragma once

#include "types.h"

#include <variant>
#include <tuple>
#include <type_traits>
#include <utility>

// PChoice
namespace ps {
template <typename T, typename Variant>
struct AddToVariant;

template <typename T, typename... Ts>
struct AddToVariant<T, std::variant<Ts...>> {
    using Type = std::conditional_t<(std::is_same_v<T, Ts> || ...), std::variant<Ts...>,
                                    std::variant<Ts..., T>>;
};

template <typename Tuple>
struct FormVariantTypes;

template <>
struct FormVariantTypes<std::tuple<>> {
    using Type = std::variant<>;
};

template <typename T, typename... Ts>
struct FormVariantTypes<std::tuple<T, Ts...>> {
    using Tail = typename FormVariantTypes<std::tuple<Ts...>>::Type;

    using Type = typename AddToVariant<T, Tail>::Type;
};

template <CParser... Parsers>
    requires(sizeof...(Parsers) > 0)
struct PChoice {
    PChoice() = default;

    explicit constexpr PChoice(Parsers...) {
    }

    using RawOutputTypes =
        std::tuple<decltype(std::declval<Parsers>()(std::declval<Input>()).value().val)...>;

    using FilteredOutputTypes = typename FormVariantTypes<RawOutputTypes>::Type;

    using ReturnType = ParseResult<FilteredOutputTypes>;

    static constexpr ReturnType operator()(Input in) {
        return ChoiceImpl<Parsers...>::Parse(in);
    }

private:
    template <typename...>
    struct ChoiceImpl;

    template <typename Current>
    struct ChoiceImpl<Current> {
        static constexpr ReturnType Parse(Input in) {
            auto result = Current{}(in);

            if (result.has_value()) {
                return Output<FilteredOutputTypes>(result->val, result->tail);
            }

            return std::unexpected(result.error());
        }
    };

    template <typename Current, typename... Rest>
    struct ChoiceImpl<Current, Rest...> {
        static constexpr ReturnType Parse(Input in) {
            auto result = Current{}(in);

            if (result.has_value()) {
                return Output<FilteredOutputTypes>(result->val, result->tail);
            }

            return ChoiceImpl<Rest...>::Parse(in);
        }
    };
};
}  // namespace ps

// PSeq
namespace ps {
template <typename Tuple>
struct RemoveUnitTypesFromTuple;

template <>
struct RemoveUnitTypesFromTuple<std::tuple<>> {
    using Type = std::tuple<>;
};

template <typename T, typename... Ts>
struct RemoveUnitTypesFromTuple<std::tuple<T, Ts...>> {
private:
    using Tail = typename RemoveUnitTypesFromTuple<std::tuple<Ts...>>::Type;

public:
    using Type = std::conditional_t<std::is_same_v<T, Unit>, Tail,
                                    decltype(std::tuple_cat(std::declval<std::tuple<T>>(),
                                                            std::declval<Tail>()))>;
};

template <CParser... Parsers>
    requires(sizeof...(Parsers) > 0)
struct PSeq {
    PSeq() = default;

    explicit constexpr PSeq(Parsers...) {
    }

    using RawOutputTypes =
        std::tuple<decltype(std::declval<Parsers>()(std::declval<Input>()).value().val)...>;

    using FilteredOutputTypes = typename RemoveUnitTypesFromTuple<RawOutputTypes>::Type;

    using ReturnType = ParseResult<FilteredOutputTypes>;

    using ImplReturnType = std::variant<ReturnType, ParseError>;

    constexpr ReturnType operator()(Input in) const {
        ImplReturnType result = SeqImpl<std::tuple<>, Parsers...>::Parse(in, std::tuple<>{});

        if (std::holds_alternative<ParseError>(result)) {
            return std::unexpected(std::get<ParseError>(result));
        } else {
            return std::get<ReturnType>(result);
        }
    }

private:
    template <typename, typename...>
    struct SeqImpl;

    template <typename Accum>
    struct SeqImpl<Accum> {
        static constexpr ImplReturnType Parse(Input in, Accum acc) {
            return Output(acc, in);
        }
    };

    template <typename Accum, typename Current, typename... Rest>
    struct SeqImpl<Accum, Current, Rest...> {
        using CurOutput = decltype(Current{}(std::declval<Input>()).value().val);

        using NewAccum = std::conditional_t<std::is_same_v<CurOutput, Unit>, Accum,
                                            decltype(std::tuple_cat(std::declval<Accum>(),
                                                                    std::tuple<CurOutput>{}))>;

        static constexpr ImplReturnType Parse(Input in, Accum acc) {
            ParseResult<CurOutput> result = Current{}(in);

            if (!result.has_value()) {
                return result.error();
            }

            Input new_in = result->tail;

            if constexpr (std::is_same_v<CurOutput, Unit>) {
                return SeqImpl<Accum, Rest...>::Parse(new_in, acc);
            } else {
                NewAccum new_acc = std::tuple_cat(acc, std::tuple{result->val});

                return SeqImpl<NewAccum, Rest...>::Parse(new_in, new_acc);
            }
        }
    };
};
}  // namespace ps
