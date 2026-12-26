//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_ACTION_FORMAT_HPP
#define LUDI_DCTL_DETAIL_ACTION_FORMAT_HPP

#include <ludi/dctl/detail/action/basic_action.hpp> // basic_action
#include <ludi/dctl/detail/rules/basic_rules.hpp>   // notation
#include <ludi/dctl/detail/util/format_style.hpp>   // parse_style
#include <ludi/geom/labels.hpp>                     // to_algebraic, to_numeric
#include <ludi/geom/point.hpp>                      // point
#include <array>                                    // array
#include <cstdint>                                  // uint8_t
#include <format>                                   // format_to, formatter
#include <string_view>                              // string_view

namespace ludi::dctl::detail {

enum class action_style : std::uint8_t
{
        algebraic,
        numeric,
        hub,
};

inline constexpr auto action_styles = std::array<std::string_view, 3>{"algebraic", "numeric", "hub"};

} // namespace ludi::dctl::detail

// An action renders as its first and its last square, a jump's apart from a push's by the rules' separators: algebraic or
// numeric, and without a name as the rules prescribe. As hub, it also has every square it captures: 32-28, or 28x19x23.
template<class Rules, class Board>
// NOLINTNEXTLINE(bugprone-std-namespace-modification): permitted by [namespace.std]/2 for a program-defined type
struct std::formatter<ludi::dctl::basic_action<Rules, Board>>
{
        using action_style = ludi::dctl::detail::action_style;

        action_style style = Rules::notation == ludi::dctl::notation::algebraic ? action_style::algebraic : action_style::numeric;

        constexpr auto parse(auto& ctx)
        {
                return ludi::dctl::detail::parse_style(ctx, ludi::dctl::detail::action_styles, style);
        }

        auto format(ludi::dctl::basic_action<Rules, Board> const& a, auto& ctx) const
        {
                auto const number    = [](auto sq) { return ludi::geom::to_numeric(Board::spec, static_cast<ludi::geom::point>(sq)); };
                auto const separator = a.is_jump() ? Rules::jumpsep : Rules::pushsep;
                switch (style) {
                        case action_style::algebraic:
                                return std::format_to(ctx.out(), "{}{}{}", ludi::geom::to_algebraic(static_cast<ludi::geom::point>(a.from())), separator, ludi::geom::to_algebraic(static_cast<ludi::geom::point>(a.dest())));
                        case action_style::hub: {
                                auto out = std::format_to(ctx.out(), "{}{}{}", number(a.from()), a.is_jump() ? 'x' : '-', number(a.dest()));
                                for (auto const sq : a.captured_pieces()) {
                                        out = std::format_to(out, "x{}", number(sq));
                                }
                                return out;
                        }
                        case action_style::numeric:
                        default:
                                return std::format_to(ctx.out(), "{:02}{}{:02}", number(a.from()), separator, number(a.dest()));
                }
        }
};

#endif // LUDI_DCTL_DETAIL_ACTION_FORMAT_HPP
