//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_GAME_TERMINAL_HPP
#define LUDI_DCTL_DETAIL_GAME_TERMINAL_HPP

#include <ludi/dctl/detail/game/goals.hpp>  // contains, goals
#include <ludi/dctl/detail/state/color.hpp> // black_c, white_c
#include <ludi/dctl/detail/state/piece.hpp> // king_c
#include <cstdint>                          // uint8_t
#include <optional>                         // nullopt, optional

namespace ludi::dctl {

// How play ended, for the utility to score.
enum class terminal_type : std::uint8_t
{
        no_action_left,
        first_king,
};

// Where play ends under the goals of a game, or nullopt where it goes on.
template<goals G>
struct terminal
{
        static_assert(contains(G, goals::no_action_left), "a side without an action cannot go on, so that has to end the game");

        template<class Transition, class State>
        [[nodiscard]] static constexpr auto operator()(Transition const& t, State const& s) noexcept
                -> std::optional<terminal_type>
        {
                if constexpr (contains(G, goals::first_king)) {
                        if (s.num_pieces(black_c, king_c) != s.num_pieces(white_c, king_c)) {
                                return terminal_type::first_king;
                        }
                }
                if (t.empty(s)) {
                        return terminal_type::no_action_left;
                }
                return std::nullopt;
        }
};

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_GAME_TERMINAL_HPP
