#ifndef IRIS_ZZ_X4_CHAR_CHAR_CLASS_HPP
#define IRIS_ZZ_X4_CHAR_CHAR_CLASS_HPP

/*=============================================================================
    Copyright (c) 2001-2014 Joel de Guzman
    Copyright (c) 2025 Nana Sakisaka
    Copyright (c) 2026 The Iris Project Contributors

    Distributed under the Boost Software License, Version 1.0. (See accompanying
    file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
==============================================================================*/

#include <iris/config.hpp> // IWYU pragma: keep

#include <iris/x4/char/detail/cast_char.hpp>
#include <iris/x4/char/char_parser.hpp>
#include <iris/x4/char/char_class_tags.hpp>
#include <iris/x4/char/case_compare.hpp>

#include <iris/x4/char_encoding/standard/char_properties.hpp>
#include <iris/x4/char_encoding/standard.hpp>

#include <iris/x4/core/skip_over.hpp>
#include <iris/x4/core/traits/char_encoding_traits.hpp>

#include <concepts>
#include <iterator>
#include <utility>

#include <cassert>

namespace iris::x4 {

namespace detail {

template<class Encoding>
struct char_class_base
{
    using classify_type = Encoding::classify_type;

#define IRIS_X4_CLASSIFY(name) \
    template<class Char> \
    [[nodiscard]] static constexpr bool \
    is(char_classes::name##_tag, Char ch) noexcept \
    { \
        static_assert(std::same_as<Char, classify_type>); \
        return (char_encoding::char_properties<Encoding>::is##name)(detail::cast_char<classify_type>(ch)); \
    }

    template<class Char>
    [[nodiscard]] static constexpr bool is(char_classes::char_tag, Char ch) noexcept
    {
        static_assert(std::same_as<Char, classify_type>);
        return Encoding::ischar(detail::cast_char<classify_type>(ch));
    }

    template<class Char>
    [[nodiscard]] static constexpr bool is(char_classes::space_tag, Char ch) noexcept
    {
        static_assert(std::same_as<Char, classify_type>);
        return Encoding::isspace(detail::cast_char<classify_type>(ch));
    }

    template<class Char>
    [[nodiscard]] static constexpr bool is(char_classes::blank_tag, Char ch) noexcept
    {
        static_assert(std::same_as<Char, classify_type>);
        return (Encoding::isblank)(detail::cast_char<classify_type>(ch));
    }

    IRIS_X4_CLASSIFY(alnum)
    IRIS_X4_CLASSIFY(alpha)
    IRIS_X4_CLASSIFY(digit)
    IRIS_X4_CLASSIFY(xdigit)
    IRIS_X4_CLASSIFY(cntrl)
    IRIS_X4_CLASSIFY(graph)
    IRIS_X4_CLASSIFY(lower)
    IRIS_X4_CLASSIFY(print)
    IRIS_X4_CLASSIFY(punct)
    IRIS_X4_CLASSIFY(upper)

#undef IRIS_X4_CLASSIFY
};

} // detail

template<class Encoding, class Tag>
struct char_class_parser : char_parser<char_class_parser<Encoding, Tag>, typename Encoding::char_type>
{
    using encoding_type = Encoding;
    using tag = Tag;
    using char_type = Encoding::char_type;
    using classify_type = Encoding::classify_type;
    using attribute_type = char_type;

    static constexpr bool has_attribute = true;

    [[nodiscard]] static constexpr bool
    test(std::same_as<char_type> auto const ch) noexcept
    {
        auto const classify_ch = static_cast<classify_type>(ch);
        return encoding_type::ischar(classify_ch)
            && detail::char_class_base<Encoding>::is(
                tag{},
                static_cast<Encoding::classify_type>(classify_ch)
            );
    }

    [[nodiscard]] static constexpr bool
    test(std::same_as<typename Encoding::char_type> auto const ch, auto const& ctx) noexcept
    {
        auto const classify_ch = static_cast<Encoding::classify_type>(ch);
        return encoding_type::ischar(classify_ch)
            && detail::char_class_base<Encoding>::is(
                x4::get_case_compare<Encoding>(ctx).get_char_class_tag(tag{}),
                static_cast<Encoding::classify_type>(classify_ch)
            );
    }

    static void
    test(auto const, auto const&) = delete; // Mixing incompatible char types is not allowed. Did you forget `static_cast<typename Encoding::classify_type>(ch)`?
};

#define IRIS_X4_CHAR_CLASS(encoding, name) \
    namespace encoding { \
    [[maybe_unused]] inline constexpr char_class_parser<char_encoding::encoding, char_classes::name##_tag> name{}; \
    } /* encoding */ \
    namespace parsers::encoding { \
    using x4::encoding::name; \
    } /* parsers::encoding */

#define IRIS_X4_CHAR_CLASSES(encoding) \
    IRIS_X4_CHAR_CLASS(encoding, alnum) \
    IRIS_X4_CHAR_CLASS(encoding, alpha) \
    IRIS_X4_CHAR_CLASS(encoding, digit) \
    IRIS_X4_CHAR_CLASS(encoding, xdigit) \
    IRIS_X4_CHAR_CLASS(encoding, cntrl) \
    IRIS_X4_CHAR_CLASS(encoding, graph) \
    IRIS_X4_CHAR_CLASS(encoding, lower) \
    IRIS_X4_CHAR_CLASS(encoding, print) \
    IRIS_X4_CHAR_CLASS(encoding, punct) \
    IRIS_X4_CHAR_CLASS(encoding, space) \
    IRIS_X4_CHAR_CLASS(encoding, blank) \
    IRIS_X4_CHAR_CLASS(encoding, upper)

IRIS_X4_CHAR_CLASSES(standard)

#undef IRIS_X4_CHAR_CLASS
#undef IRIS_X4_CHAR_CLASSES


template<class Tag>
struct unicode_char_class_parser;

namespace detail {

template<X4Subject Skipper>
struct to_builtin_t {};

struct to_builtin_fn
{
    template<X4Subject Skipper>
    [[nodiscard]] static constexpr decltype(auto)
    operator()(Skipper&& skipper) noexcept
    {
        return skipper;
    }

    template<class Encoding>
    [[nodiscard]] static constexpr builtin_skipper_kind
    operator()(char_class_parser<Encoding, char_classes::blank_tag> const&) noexcept
    {
        return builtin_skipper_kind::blank;
    }

    template<class Encoding>
    [[nodiscard]] static constexpr builtin_skipper_kind
    operator()(char_class_parser<Encoding, char_classes::space_tag> const&) noexcept
    {
        return builtin_skipper_kind::space;
    }

    [[nodiscard]] static constexpr builtin_skipper_kind
    operator()(unicode_char_class_parser<char_classes::blank_tag> const&) noexcept
    {
        return builtin_skipper_kind::blank;
    }

    [[nodiscard]] static constexpr builtin_skipper_kind
    operator()(unicode_char_class_parser<char_classes::space_tag> const&) noexcept
    {
        return builtin_skipper_kind::space;
    }
};

// ------------------------------------------------

template<class CharClassTag, std::forward_iterator It, std::sentinel_for<It> Se>
constexpr void builtin_skip_over(It& first, Se const& last) noexcept
{
    using CharT = std::remove_cvref_t<std::iter_value_t<It>>;
    static_assert(CharLike<CharT>);

    using Encoding = char_encoding_for<CharT>;
    using Parser = char_class_parser<Encoding, CharClassTag>;

    while (first != last && Parser::test(*first)) {
        ++first;
    }
}

// Need to sync this implementation with `skip_gen` ("skip.hpp")
template<std::forward_iterator It, std::sentinel_for<It> Se>
constexpr void builtin_skip_over(It& first, Se const& last, builtin_skipper_kind const kind) noexcept
{
    switch (kind) {
    case builtin_skipper_kind::no_skip: return;
    case builtin_skipper_kind::blank: return detail::builtin_skip_over<char_classes::blank_tag>(first, last);
    case builtin_skipper_kind::space: return detail::builtin_skip_over<char_classes::space_tag>(first, last);
    default:
        assert(false && "unsupported builtin skipper type");
        std::unreachable();
    }
}

} // detail

[[maybe_unused]] inline constexpr detail::to_builtin_fn to_builtin{};


// Forward declaration in "skip_over.hpp"
template<std::forward_iterator It, std::sentinel_for<It> Se, class Context>
    requires has_context_of<Context, contexts::skipper, builtin_skipper_kind>
constexpr void skip_over(It& first, Se const& last, Context const& ctx, [[maybe_unused]] skip_origin const origin)
{
    builtin_skipper_kind const kind = x4::get<contexts::skipper>(ctx);

    if constexpr (detail::has_error_handler_and_on_skip<It, Context>) {
        auto& error_handler = x4::get<contexts::error_handler>(ctx);
        It const skip_first = first;
        error_handler.on_skip(skip_first, skip_first, ctx, origin, skipper_state::pre_skip);

        detail::builtin_skip_over(first, last, kind);

        error_handler.on_skip(skip_first, std::as_const(first), ctx, origin, skipper_state::post_skip);

    } else {
        detail::builtin_skip_over(first, last, kind);
    }
}

} // iris::x4

#endif
