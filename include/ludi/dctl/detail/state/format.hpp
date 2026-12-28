//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_STATE_FORMAT_HPP
#define LUDI_DCTL_DETAIL_STATE_FORMAT_HPP

#include <ludi/dctl/detail/state/basic_state.hpp> // state
#include <ludi/dctl/detail/ui/diagram.hpp>        // diagram
#include <ludi/dctl/detail/ui/pdn/state.hpp>      // token_set, write
#include <ludi/dctl/detail/ui/squares.hpp>        // dxp_token_set, hub_token_set, write_squares
#include <ludi/dctl/detail/util/format_style.hpp> // parse_style
#include <ludi/geom/bit_board/format.hpp>         // IWYU pragma: keep; formatter
#include <array>                                  // array
#include <cstdint>                                // uint8_t
#include <format>                                 // format_to, formatter
#include <string_view>                            // string_view

namespace ludi::dctl::detail {

enum class state_style : std::uint8_t
{
        diagram,
        fen,
        hub,
        dxp,
};

inline constexpr auto state_styles = std::array<std::string_view, 4>{"diagram", "fen", "hub", "dxp"};

} // namespace ludi::dctl::detail

// A state renders as a diagram of its board, which is also what it does without a name, as its fen, or as the protocols hub
// and dxp have it: the side to move, and then a character for every square.
template<class Rules, class Board>
// NOLINTNEXTLINE(bugprone-std-namespace-modification): permitted by [namespace.std]/2 for a program-defined type
struct std::formatter<ludi::dctl::detail::state<Rules, Board>>
{
        using state_style = ludi::dctl::detail::state_style;

        state_style style = state_style::diagram;

        constexpr auto parse(auto& ctx)
        {
                return ludi::dctl::detail::parse_style(ctx, ludi::dctl::detail::state_styles, style);
        }

        auto format(ludi::dctl::detail::state<Rules, Board> const& s, auto& ctx) const
        {
                switch (style) {
                        case state_style::fen:
                                return std::format_to(ctx.out(), "{}", ludi::dctl::pdn::write<>()(s));
                        case state_style::hub:
                                return std::format_to(ctx.out(), "{}", ludi::dctl::detail::write_squares<ludi::dctl::detail::hub_token_set>(s));
                        case state_style::dxp:
                                return std::format_to(ctx.out(), "{}", ludi::dctl::detail::write_squares<ludi::dctl::detail::dxp_token_set>(s));
                        case state_style::diagram:
                        default:
                                return std::format_to(ctx.out(), "{}", ludi::dctl::diagram<ludi::dctl::pdn::token_set>(s));
                }
        }
};

#endif // LUDI_DCTL_DETAIL_STATE_FORMAT_HPP
