//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_GAME_GOALS_HPP
#define LUDI_DCTL_DETAIL_GAME_GOALS_HPP

#include <cstdint> // uint8_t
#include <utility> // to_underlying

namespace ludi::dctl {

// What a game is played for: a set of flags, and the sets that go by a name.
enum class goals : std::uint8_t
{
        no_action_left = 1U << 0U, // the first side to run out of actions loses
        first_king     = 1U << 1U, // the first side to get a king wins
        misere         = 1U << 2U, // whoever would win loses instead

        standard     = no_action_left,
        giveaway     = no_action_left | misere,
        breakthrough = no_action_left | first_king,
};

[[nodiscard]] constexpr auto operator|(goals a, goals b) noexcept
        -> goals
{
        return static_cast<goals>(std::to_underlying(a) | std::to_underlying(b));
}

// The goals of a that are not in b.
[[nodiscard]] constexpr auto operator-(goals a, goals b) noexcept
        -> goals
{
        return static_cast<goals>(std::to_underlying(a) & ~unsigned{std::to_underlying(b)});
}

[[nodiscard]] constexpr auto contains(goals set, goals flag) noexcept
        -> bool
{
        return (std::to_underlying(set) & std::to_underlying(flag)) != 0;
}

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_GAME_GOALS_HPP
