#ifndef IRIS_ZZ_X4_CORE_SKIP_OVER_HPP
#define IRIS_ZZ_X4_CORE_SKIP_OVER_HPP

/*=============================================================================
    Copyright (c) 2001-2014 Joel de Guzman
    Copyright (c) 2017 wanghan02
    Copyright (c) 2024-2025 Nana Sakisaka
    Copyright (c) 2026 The Iris Project Contributors

    Distributed under the Boost Software License, Version 1.0. (See accompanying
    file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
==============================================================================*/

#include <iris/config.hpp> // IWYU pragma: keep

#include <iris/x4/core/unused.hpp>
#include <iris/x4/core/context.hpp>
#include <iris/x4/core/parser.hpp>
#include <iris/x4/core/skipper.hpp>

#include <iterator>
#include <type_traits>
#include <utility>

namespace iris::x4 {

namespace contexts {

struct error_handler;

// Tag used to find the skipper from the context
struct skipper
{
    static constexpr bool is_unique = true;
};

} // contexts

using skipper_tag [[deprecated("Use `x4::contexts::skipper`")]] = contexts::skipper;

// `T` is some custom error handler type
template<class T, class It, class Context>
struct has_on_skip;

// `T` is some custom error handler type
template<class T, std::forward_iterator It, class Context>
struct has_on_skip<T, It, Context> : std::bool_constant<
    requires(T error_handler) {
        error_handler.on_skip(
            std::declval<It const&>(), // first
            std::declval<It const&>(), // last
            std::declval<Context const&>(),
            std::declval<skip_origin const&>(),
            std::declval<skipper_state>()
        );
    }
>
{};

namespace detail {

template<builtin_skipper_kind Kind>
struct builtin_skipper_traits;

template<>
struct builtin_skipper_traits<builtin_skipper_kind::blank>
{
    static constexpr char const* name = "blank";
};

template<>
struct builtin_skipper_traits<builtin_skipper_kind::space>
{
    static constexpr char const* name = "space";
};

template<class It, class Context>
concept has_error_handler_and_on_skip =
    has_context<Context, contexts::error_handler> &&
    has_on_skip<get_context_t<contexts::error_handler, Context>, It, Context>::value;

} // detail

template<std::forward_iterator It, std::sentinel_for<It> Se, class Context>
    requires
        has_context<Context, contexts::skipper> &&
        (!has_context_of<Context, contexts::skipper, builtin_skipper_kind>) &&
        X4Subject<get_context_plain_t<contexts::skipper, Context>>
constexpr void skip_over(It& first, Se const& last, Context const& ctx, [[maybe_unused]] skip_origin const origin = skip_origin::parser)
{
    auto const& skipper = x4::get<contexts::skipper>(ctx);

    // A custom skipper may require the context object as-is. However, we should omit the
    // `contexts::skipper` because not doing so would invoke infinite instantiation when
    // the skipper itself has a recursive skipper.

    // Declare a concrete alias type; MSVC prints the alias instead of actual type,
    // which makes the compilation error significantly shorter.
    using NoSkipperContext = std::remove_cvref_t<decltype(x4::remove_first_context<contexts::skipper>(ctx))>;
    auto const& local_ctx = detail::named_context<NoSkipperContext>(x4::remove_first_context<contexts::skipper>(ctx));

    if constexpr (detail::has_error_handler_and_on_skip<It, Context>) {
        auto& error_handler = x4::get<contexts::error_handler>(ctx);
        It const skip_first = first;
        error_handler.on_skip(skip_first, skip_first, ctx, origin, skipper_state::pre_skip);

        while (skipper.parse(first, last, local_ctx, unused)) { /* loop */ }

        error_handler.on_skip(skip_first, std::as_const(first), ctx, origin, skipper_state::post_skip);

    } else {
        while (skipper.parse(first, last, local_ctx, unused)) { /* loop */ }
    }
}

// Implemented in `char_class.hpp`
template<std::forward_iterator It, std::sentinel_for<It> Se, class Context>
    requires has_context_of<Context, contexts::skipper, builtin_skipper_kind>
constexpr void skip_over(It& first, Se const& last, Context const& ctx, skip_origin origin = skip_origin::parser);


template<std::forward_iterator It, std::sentinel_for<It> Se, class Context>
    requires (!has_context<Context, contexts::skipper>)
constexpr void skip_over(It& first, Se const&, Context const& ctx, [[maybe_unused]] skip_origin const origin = skip_origin::parser)
{
    if constexpr (detail::has_error_handler_and_on_skip<It, Context>) {
        auto& error_handler = x4::get<contexts::error_handler>(ctx);
        It const skip_first = first;
        error_handler.on_skip(skip_first, skip_first, ctx, origin, skipper_state::pre_skip);
        error_handler.on_skip(skip_first, skip_first, ctx, origin, skipper_state::post_skip);
    }
}

} // iris::x4

#endif
