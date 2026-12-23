#ifndef IRIS_ZZ_X4_DEBUG_ERROR_REPORTING_HPP
#define IRIS_ZZ_X4_DEBUG_ERROR_REPORTING_HPP

/*=============================================================================
    Copyright (c) 2014 Joel de Guzman
    Copyright (c) 2025 Nana Sakisaka
    Copyright (c) 2026 The Iris Project Contributors

    Distributed under the Boost Software License, Version 1.0. (See accompanying
    file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
==============================================================================*/

#include <iris/x4/debug/error_handler.hpp>
#include <iris/x4/debug/print_attribute.hpp>

#include <iris/x4/core/unused.hpp>
#include <iris/x4/core/skipper.hpp>

#include <iris/colorize_format.hpp>

#include <concepts>
#include <format>
#include <ranges>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

#include <cstddef> // IWYU pragma: keep

namespace iris::x4 {

template<std::forward_iterator It, std::sentinel_for<It> Se = It>
class default_error_handler
{
public:
    using iterator_type = It;
    using sentinel_type = Se;

    static constexpr int indent_space_width = 2;
    static constexpr int code_points_to_print = 20;
    static constexpr int highlight_chars = 2;

    inline static auto const colorize_cfg = iris::ansi_colorize::colorizer<>::make_config({
        {"$tag",   "fg:rgb(140,140,140)"},
        {"$text",  "fg:rgb(249,190,182)"},
        {"$key",   "fg:rgb(118,118,118)|bold"},
        {"$attr",  "fg:rgb(145,220,254)"},
        {"$fail",  "fg:rgb(141,44,43)|bold"},

        // source highlight for expectation failure
        {"$expect_left",  "bg:rgb(40,40,140)"},
        {"$expect_right", "bg:rgb(120,0,0)"},
    });

    [[nodiscard]] static bool is_internal_rule(std::string_view rule_name) noexcept
    {
        if (rule_name.empty()) return true;
        if (rule_name.starts_with(std::string_view{"__"})) return true;
        return false;
    }

    default_error_handler(It source_first, Se source_last, std::string* error_out, std::string* trace_out, std::filesystem::path file_path = {})
        : source_first_(std::move(source_first))
        , source_last_(std::move(source_last))
        , error_out_(error_out)
        , trace_out_(trace_out)
        , file_path_(std::move(file_path))
    {
    }

    [[nodiscard]] It source_first() const { return source_first_; }
    [[nodiscard]] Se source_last() const { return source_last_; }

    [[nodiscard]] std::string* error_out() const noexcept { return error_out_; }
    [[nodiscard]] std::string* trace_out() const noexcept { return trace_out_; }
    [[nodiscard]] std::filesystem::path const& file_path() const noexcept { return file_path_; }

    //template<class Context, X4Attribute Attr>
    //void on_success(It const first, std::sentinel_for<It> auto const last, Context const& /*ctx*/, Attr& attr)
    //{
    //}

    template<class Context>
    void on_expectation_failure(It const, std::sentinel_for<It> auto const, Context const& /*ctx*/, expectation_failure<It> const& failure)
    {
        this->print_expectation(failure.where(), "error: expecting `" + failure.which() + "` here:");
    }

    template<class Context, X4Attribute Attr>
    void on_trace(
        It const& first,
        std::sentinel_for<It> auto const& last,
        Context const& /*ctx*/,
        Attr const& attr,
        std::string_view const& rule_name,
        tracer_state const state
    )
    {
        using enum tracer_state;

        if (!this->trace_out()) return;

        switch (state) {
        case pre_parse:
            if (default_error_handler::is_internal_rule(rule_name)) ++tracer_internal_rule_stack_;
            if (tracer_internal_rule_stack_ > 0) break;

            this->print_indent(tracer_indent_++);
            this->print_trace("[$tag]<{}>[/$tag]\n", rule_name);
            this->print_some("try   ", first, last);
            break;

        case parse_succeeded:
            if (default_error_handler::is_internal_rule(rule_name)) {
                --tracer_internal_rule_stack_;
                if (tracer_internal_rule_stack_ >= 0) break;

            } else {
                if (tracer_internal_rule_stack_ > 0) break;
            }
            this->print_some("ok    ", first, last);

            if constexpr (!std::same_as<Attr, unused_type>) {
                this->print_indent(tracer_indent_);

                this->print_trace("attr  ");
                this->print_trace("[$attr]");
                x4::print_attribute(*this->trace_out(), attr);
                this->print_trace("[/$attr]\n");
            }
            this->print_indent(--tracer_indent_);

            this->print_trace("[$tag]</{}>[/$tag]\n", rule_name);
            break;

        case parse_failed:
            if (default_error_handler::is_internal_rule(rule_name)) {
                --tracer_internal_rule_stack_;
                if (tracer_internal_rule_stack_ >= 0) break;

            } else {
                if (tracer_internal_rule_stack_ > 0) break;
            }

            this->print_indent(tracer_indent_);
            this->print_trace("[$fail]fail[/$fail]\n");
            this->print_indent(--tracer_indent_);

            this->print_trace("[$tag]</{}>[/$tag]\n", rule_name);
            break;

        default:
            break;
        }
    }

    template<class Context>
    void on_skip(
        It const& /*first*/,
        It const& /*last*/,
        Context const& /*ctx*/,
        skip_origin const /*origin*/,
        skipper_state const state
    ) noexcept
    {
        switch (state) {
        case skipper_state::pre_skip:
            ++tracer_skip_depth_;
            break;

        case skipper_state::post_skip:
            --tracer_skip_depth_;
            break;
        }
    }

    [[nodiscard]] bool is_default_trace_enabled() const noexcept
    {
        return trace_out_ && tracer_skip_depth_ == 0;
    }

    void print_line_highlight(std::ranges::subrange<It> const line, It const& err_pos) const
    {
        if (!error_out_) return;

        using char_type = std::iterator_traits<It>::value_type;
        using string_view_type = std::basic_string_view<char_type>;

        auto const [left_it, left_count] = iris::unicode::bounded_prev(line.begin(), err_pos, highlight_chars);
        auto const [right_it, right_count] = iris::unicode::bounded_next(err_pos, line.end(), highlight_chars);

        if (left_count > 0) {
            this->print_error(
                "{}[$expect_left]{}[/$expect_left]",
                iris::unicode::transcode<char>(string_view_type{line.begin(), left_it}),
                iris::unicode::transcode<char>(string_view_type{left_it, err_pos})
            );
        }
        if (right_count > 0) {
            this->print_error(
                "[$expect_right]{}[/$expect_right]{}",
                iris::unicode::transcode<char>(string_view_type{err_pos, right_it}),
                iris::unicode::transcode<char>(string_view_type{right_it, line.end()})
            );
        }
        *error_out_ += '\n';
    }

private:
    template<class... Args>
    void print_error(std::string_view fmt_str, Args&&... args) const
    {
        iris::colorize_format_to(std::back_inserter(*error_out_), colorize_cfg, fmt_str, std::forward<Args>(args)...);
    }

    template<class... Args>
    void print_trace(std::string_view fmt_str, Args&&... args) const
    {
        iris::colorize_format_to(std::back_inserter(*trace_out_), colorize_cfg, fmt_str, std::forward<Args>(args)...);
    }

    void print_indent(int const n) const
    {
        trace_out_->append(static_cast<std::size_t>(n * indent_space_width), ' ');
    }

    void print_some(char const* tag, It const& first, It const& last) const
    {
        this->print_indent(tracer_indent_);

        if (first == last) {
            this->print_trace("{}[$key]eoi[/$key]\n", tag);
            return;
        }

        this->print_trace("{}[$key]|[/$key]", tag);

        this->print_trace("[$text]");
        x4::print_chars(*trace_out_, first, last, code_points_to_print);
        this->print_trace("[/$text][$key]|[/$key]\n");
    }

    void print_expectation(It err_pos, std::string_view error_message) const
    {
        if (!error_out_) return;

        x4::skip_whitespace_for_print(err_pos, source_last_);

        this->print_file_line(x4::calc_line_number(source_first_, err_pos));
        *error_out_ += error_message;
        *error_out_ += '\n';

        std::ranges::subrange<It> const line{
            x4::fetch_line_start(source_first_, err_pos),
            x4::fetch_line_last(err_pos, source_last_)
        };
        this->print_line_highlight(line, err_pos);
    }

    // A template so that `std::format_to` is instantiated lazily
    template<std::integral Line>
    void print_file_line(Line const line) const
    {
        if (!error_out_) return;

        if (file_path_.empty()) {
            std::format_to(std::back_inserter(*error_out_), "[in-memory source]({}): ", line);
        } else {
            std::format_to(std::back_inserter(*error_out_), "{}({}): ", file_path_.string(), line);
        }
    }

    It source_first_;
    Se source_last_;
    std::string* error_out_ = nullptr, *trace_out_ = nullptr;
    std::filesystem::path file_path_;

    int tracer_internal_rule_stack_ = 0;
    int tracer_skip_depth_ = 0;
    int tracer_indent_ = 0;
};

} // iris::x4

#endif
