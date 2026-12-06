/*=============================================================================
    Copyright (c) 2026 The Iris Project Contributors

    Distributed under the Boost Software License, Version 1.0. (See accompanying
    file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
=============================================================================*/

#include "iris_x4_test.hpp"

#include <iris/x4/rule.hpp>
#include <iris/x4/char_string_literal.hpp>
#include <iris/x4/char/char.hpp>
#include <iris/x4/char/char_class.hpp>
#include <iris/x4/core/skip_over.hpp>
#include <iris/x4/debug/default_error_handler.hpp>
#include <iris/x4/directive/no_skip.hpp>
#include <iris/x4/directive/skip.hpp>
#include <iris/x4/directive/with.hpp>
#include <iris/x4/operator/and_predicate.hpp>
#include <iris/x4/operator/sequence.hpp>
#include <iris/x4/primitive/eoi.hpp>
#include <iris/x4/primitive/eps.hpp>

#include <iterator>
#include <string_view>
#include <utility>
#include <vector>

#include <cstddef>

using It = std::string_view::const_iterator;

struct skip_record
{
    std::ptrdiff_t first = 0;
    std::ptrdiff_t last = 0;
    x4::skip_origin origin = x4::skip_origin::parser;
    x4::skipper_state state = x4::skipper_state::pre_skip;

    bool operator==(skip_record const&) const = default;
};

struct skip_recorder
{
    It input_first;
    std::vector<skip_record> records;

    template<class Context>
    void on_skip(It const& first, It const& last, Context const& /*ctx*/, x4::skip_origin const origin, x4::skipper_state const state)
    {
        records.emplace_back(first - input_first, last - input_first, origin, state);
    }
};

struct error_handler_without_on_skip {};

[[nodiscard]] std::vector<skip_record> outermost_records(std::vector<skip_record> const& records)
{
    std::vector<skip_record> outermost;
    int depth = 0;
    for (auto const& record : records) {
        if (record.state == x4::skipper_state::pre_skip) {
            if (depth++ == 0) outermost.emplace_back(record);

        } else {
            if (--depth == 0) outermost.emplace_back(record);
        }
    }
    return outermost;
}

constexpr auto comment = x4::lit("/*c*/");

struct on_success_rule_base
{
    template<class Context>
    void on_success(It const& /*first*/, It const& /*last*/, Context const& /*ctx*/, unused_type const& /*attr*/) const noexcept
    {}
};

IRIS_X4_DECLARE(on_success_x_rule, unused_type, on_success_rule_base);
constexpr auto on_success_x_rule_def = x4::lit('x');
IRIS_X4_DEFINE(on_success_x_rule);

TEST_CASE("on_skip")
{
    using enum x4::skipper_state;
    using enum x4::skip_origin;
    using x4::lit;
    using x4::with;
    using x4::contexts::error_handler;

    STATIC_CHECK(x4::has_on_skip<skip_recorder, It, unused_type>::value);
    STATIC_CHECK(x4::has_on_skip<x4::default_error_handler<It>, It, unused_type>::value);
    STATIC_CHECK(!x4::has_on_skip<error_handler_without_on_skip, It, unused_type>::value);

    // Custom skipper
    {
        constexpr std::string_view input = "/*c*/a";
        skip_recorder recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(recorder)[lit('a')], comment).completed());
        CHECK(recorder.records == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 0, parser, pre_skip},
            {0, 0, parser, post_skip},
            {5, 5, parser, pre_skip},
            {5, 5, parser, post_skip},
            {0, 5, parser, post_skip},
        });
    }
    {
        constexpr std::string_view input = "a";
        skip_recorder recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(recorder)[lit('a')], comment).completed());
        CHECK(recorder.records == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 0, parser, pre_skip},
            {0, 0, parser, post_skip},
            {0, 0, parser, post_skip},
        });
    }

    // Builtin skippers
    {
        constexpr std::string_view input = " \ta";
        skip_recorder recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(recorder)[lit('a')], x4::standard::blank).completed());
        CHECK(recorder.records == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 2, parser, post_skip},
        });
    }
    {
        constexpr std::string_view input = "\n a";
        skip_recorder recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(recorder)[lit('a')], x4::standard::space).completed());
        CHECK(recorder.records == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 2, parser, post_skip},
        });
    }
    {
        constexpr std::string_view input = "a";
        skip_recorder recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(recorder)[lit('a')], x4::standard::space).completed());
        CHECK(recorder.records == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 0, parser, post_skip},
        });
    }

    // No skipper, and skipping disabled by `no_skip`
    {
        constexpr std::string_view input = "a";
        skip_recorder recorder{input.begin(), {}};
        auto first = input.begin();
        REQUIRE(with<error_handler>(recorder)[lit('a')].parse(first, input.end(), unused, unused));
        CHECK(recorder.records == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 0, parser, post_skip},
        });
    }
    {
        constexpr std::string_view input = " a";
        skip_recorder recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(recorder)[x4::no_skip[lit(' ') >> lit('a')]], x4::standard::space).completed());
        CHECK(recorder.records == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 0, parser, post_skip},
            {1, 1, parser, pre_skip},
            {1, 1, parser, post_skip},
        });
    }

    // Rule with `on_success`
    {
        constexpr std::string_view input = "  x";
        skip_recorder recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(recorder)[on_success_x_rule], x4::standard::blank).completed());
        CHECK(recorder.records == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 2, parser, post_skip},
            {0, 0, rule_on_success, pre_skip},
            {0, 2, rule_on_success, post_skip},
        });
    }
    {
        constexpr std::string_view input = "/*c*/x";
        skip_recorder recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(recorder)[on_success_x_rule], comment).completed());
        CHECK(recorder.records == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 0, parser, pre_skip},
            {0, 0, parser, post_skip},
            {5, 5, parser, pre_skip},
            {5, 5, parser, post_skip},
            {0, 5, parser, post_skip},

            {0, 0, rule_on_success, pre_skip},
            {0, 0, parser, pre_skip},
            {0, 0, parser, post_skip},
            {5, 5, parser, pre_skip},
            {5, 5, parser, post_skip},
            {0, 5, rule_on_success, post_skip},
        });
    }

    // A comment skipped inside a lookahead and then read as content by `no_skip` must be
    // distinguishable from a comment skipped by the accepted parse
    {
        constexpr std::string_view input = "/*c*/";
        auto const skip_comment = x4::skip(comment)[x4::eps];

        skip_recorder accepted_recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(accepted_recorder)[skip_comment >> x4::eoi]).completed());
        CHECK(outermost_records(accepted_recorder.records) == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 5, parser, post_skip},
            {5, 5, parser, pre_skip},
            {5, 5, parser, post_skip},
        });

        skip_recorder lookahead_recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(lookahead_recorder)[&skip_comment >> x4::no_skip[comment] >> x4::eoi]).completed());
        CHECK(outermost_records(lookahead_recorder.records) == std::vector<skip_record>{
            {0, 0, parser, pre_skip},
            {0, 5, parser, post_skip},
            {0, 0, parser, pre_skip},
            {0, 0, parser, post_skip},
            {5, 5, parser, pre_skip},
            {5, 5, parser, post_skip},
        });
    }

    // Error handler without `on_skip`
    {
        constexpr std::string_view input = "/*c*/a";
        error_handler_without_on_skip handler;
        REQUIRE(parse(input, with<error_handler>(handler)[lit('a')], comment).completed());
    }
    {
        constexpr std::string_view input = "/*c*/a";
        skip_recorder recorder{input.begin(), {}};
        REQUIRE(parse(input, with<error_handler>(std::as_const(recorder))[lit('a')], comment).completed());
        CHECK(recorder.records.empty());
    }
}
