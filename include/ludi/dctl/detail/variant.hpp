//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_VARIANT_HPP
#define LUDI_DCTL_DETAIL_VARIANT_HPP

#include <ludi/dctl/detail/board/board.hpp>         // board, boards
#include <ludi/dctl/detail/game/draws.hpp>          // draws, draws_def, endgames, endgames_t, repetitions
#include <ludi/dctl/detail/game/goals.hpp>          // goals
#include <ludi/dctl/detail/game/setup.hpp>          // setup
#include <ludi/dctl/detail/rules/checkers.hpp>      // rules
#include <ludi/dctl/detail/rules/czech.hpp>         // rules
#include <ludi/dctl/detail/rules/frisian.hpp>       // rules
#include <ludi/dctl/detail/rules/international.hpp> // rules
#include <ludi/dctl/detail/rules/italian.hpp>       // rules
#include <ludi/dctl/detail/rules/pool.hpp>          // rules
#include <ludi/dctl/detail/rules/rules.hpp>         // rule, rules_def
#include <ludi/dctl/detail/rules/russian.hpp>       // rules
#include <ludi/dctl/detail/rules/spanish.hpp>       // rules
#include <ludi/dctl/detail/rules/thai.hpp>          // rules
#include <ludi/dctl/detail/state/color.hpp>         // color

namespace ludi::dctl {

// A game of draughts. The rules and the board make its states and actions, the setup its first state, and the goals and the
// draws its end. Variants that differ in the last three only have the same states, actions and transitions.
struct variant
{
        rules_def rules;
        ludi::dctl::board board;
        ludi::dctl::setup setup = {}; // NOLINT(readability-redundant-member-init)
        ludi::dctl::goals goals = goals::standard;
        draws_def draws         = {}; // NOLINT(readability-redundant-member-init): none where we know of no rulebook that has any

        [[nodiscard]] friend auto operator==(variant const&, variant const&) -> bool = default;
};

// A variant is put together from its parts, the rules and a board first: rules::russian | boards::russian | draws::russian.
// Another part of the same type takes the place of the one before, but goals are flags, which add up, and which - takes away.

[[nodiscard]] constexpr auto operator|(rules_def const& r, board const& b) noexcept
        -> variant
{
        return {.rules = r, .board = b};
}

[[nodiscard]] constexpr auto operator|(variant v, rules_def const& r) noexcept
        -> variant
{
        v.rules = r;
        return v;
}

[[nodiscard]] constexpr auto operator|(variant v, rule flags) noexcept
        -> variant
{
        v.rules = v.rules | flags;
        return v;
}

[[nodiscard]] constexpr auto operator-(variant v, rule flags) noexcept
        -> variant
{
        v.rules = v.rules - flags;
        return v;
}

[[nodiscard]] constexpr auto operator|(variant v, board const& b) noexcept
        -> variant
{
        v.board = b;
        return v;
}

[[nodiscard]] constexpr auto operator|(variant v, setup const& s) noexcept
        -> variant
{
        v.setup = s;
        return v;
}

[[nodiscard]] constexpr auto operator|(variant v, goals g) noexcept
        -> variant
{
        v.goals = v.goals | g;
        return v;
}

[[nodiscard]] constexpr auto operator-(variant v, goals g) noexcept
        -> variant
{
        v.goals = v.goals - g;
        return v;
}

[[nodiscard]] constexpr auto operator|(variant v, draws_def const& d) noexcept
        -> variant
{
        v.draws = d;
        return v;
}

[[nodiscard]] constexpr auto operator|(variant v, repetitions r) noexcept
        -> variant
{
        v.draws = v.draws | r;
        return v;
}

[[nodiscard]] constexpr auto operator-(variant v, endgames_t tag) noexcept
        -> variant
{
        v.draws = v.draws - tag;
        return v;
}

namespace variants {

inline constexpr auto international = rules::international | boards::international | draws::international; // 2.1, 2.4, 2.8
inline constexpr auto brazilian     = international | boards::checkers | draws::brazilian;
inline constexpr auto canadian      = rules::international | boards::canadian;
inline constexpr auto sri_lankan    = rules::international | boards::sri_lankan;

// Two kings win against one, yet may need 16 plies for it, so the limits on international endgames do not fit.
inline constexpr auto killer = rules::international | rule::halt_behind_king | boards::international | (draws::international - endgames);

// No rulebook has draws for the giveaway. Until the first king, which ends a breakthrough, every action is by a pawn: that
// cannot go on forever, and somebody wins.
inline constexpr auto giveaway     = (international - endgames) | goals::misere;
inline constexpr auto breakthrough = international | goals::first_king | draws::none;

inline constexpr auto frisian = rules::frisian | boards::frisian | draws::frisian;
inline constexpr auto frysk   = frisian | setup{.num_empty_rows = 8}; // https://lidraughts.org/variant/frysk

inline constexpr auto checkers   = rules::checkers | boards::checkers | setup{.first_to_move = color::black} | draws::checkers; // 1.11, 1.13
inline constexpr auto suicide    = checkers | goals::misere;                                                                    // no rulebook has draws for it
inline constexpr auto kingscourt = checkers | goals::first_king | draws::none;

inline constexpr auto czech   = rules::czech | boards::czech | draws::czech;
inline constexpr auto italian = rules::italian | boards::italian | draws::italian;
inline constexpr auto pool    = rules::pool | boards::checkers | setup{.first_to_move = color::black} | draws::pool; // https://draughts.github.io/american-pool-checkers.html, 5
inline constexpr auto russian = rules::russian | boards::russian | draws::russian;
inline constexpr auto spanish = rules::spanish | boards::spanish | draws::spanish;
inline constexpr auto thai    = rules::thai | boards::thai | setup{.num_empty_rows = 4};

} // namespace variants
} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_VARIANT_HPP
