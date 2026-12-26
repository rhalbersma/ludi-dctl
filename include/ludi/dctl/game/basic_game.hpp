//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_GAME_BASIC_GAME_HPP
#define LUDI_DCTL_GAME_BASIC_GAME_HPP

#include <ludi/dctl/detail/game/setup.hpp>                 // setup
#include <ludi/dctl/detail/game/terminal.hpp>              // terminal, terminal_type
#include <ludi/dctl/detail/game/utility.hpp>               // utility
#include <ludi/dctl/detail/state/color.hpp>                // color
#include <ludi/dctl/detail/transition/basic_successor.hpp> // basic_successor
#include <ludi/dctl/detail/variant.hpp>                    // variant
#include <optional>                                        // optional

namespace ludi::dctl {

// A game composed of a transition, which plays it, a setup, where it starts, and a terminal test and a utility, which score
// where play ends.
template<class Transition, setup S, class Terminal, class Utility>
class basic_game
{
public:
        using transition_type = Transition;
        using state_type      = Transition::state_type;
        using action_type     = Transition::action_type;

        [[nodiscard]] constexpr auto transition() const noexcept
                -> transition_type
        {
                return {};
        }

        [[nodiscard]] constexpr auto initial() const noexcept
                -> state_type
        {
                return state_type::initial(S);
        }

        [[nodiscard]] constexpr auto terminal(state_type const& s) const noexcept
                -> std::optional<terminal_type>
        {
                return Terminal{}(transition(), s);
        }

        [[nodiscard]] constexpr auto is_terminal(state_type const& s) const noexcept
                -> bool
        {
                return terminal(s).has_value();
        }

        [[nodiscard]] constexpr auto utility(state_type const& s, color p) const noexcept
                -> int
        {
                if (auto const t = terminal(s)) {
                        return Utility{}(*t, s, p);
                }
                return 0;
        }
};

// The game that a variant is, without its draws, which take more than a state to tell.
template<variant const& V>
using game = basic_game<basic_successor<V>, V.setup, ludi::dctl::terminal<V.goals>, ludi::dctl::utility<V.goals>>;

} // namespace ludi::dctl

#endif // LUDI_DCTL_GAME_BASIC_GAME_HPP
