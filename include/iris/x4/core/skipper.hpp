#ifndef IRIS_ZZ_X4_CORE_SKIPPER_HPP
#define IRIS_ZZ_X4_CORE_SKIPPER_HPP

/*=============================================================================
    Copyright (c) 2026 The Iris Project Contributors

    Distributed under the Boost Software License, Version 1.0. (See accompanying
    file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
==============================================================================*/

namespace iris::x4 {

enum class skipper_state : unsigned char
{
    pre_skip,
    post_skip,
};

enum class skip_origin : unsigned char
{
    parser,          // pre-skip by a parser that consumes input, or by `lexeme`
    rule_on_success, // skip by a rule to find the start of the range passed to `on_success`
};

enum struct builtin_skipper_kind : unsigned char
{
    no_skip,
    blank,
    space,
};

} // iris::x4

#endif
