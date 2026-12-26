//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_RULES_HPP
#define LUDI_DCTL_DETAIL_RULES_RULES_HPP

#include <cstdint> // uint16_t
#include <utility> // to_underlying

namespace ludi::dctl {

// What a rulebook answers with yes or no: a set of flags. Without any, a king moves one square, a pawn jumps forward only.
enum class rule : std::uint16_t
{
        none = 0U,

        // The movement
        long_ranged_king = 1U << 0U,
        orthogonal_jumps = 1U << 1U,

        // The capture
        backward_pawn_jump = 1U << 2U,
        superior_rank_jump = 1U << 3U, // a king may not be captured by a pawn
        land_behind_piece  = 1U << 4U, // a king lands on the square behind the piece it captures
        halt_behind_king   = 1U << 5U, // a capture halts on the square behind a king that it takes last
        occupied_origin    = 1U << 6U, // a piece may not cross the square it started from
        passing_capture    = 1U << 7U, // a piece is removed as soon as it is captured
        passing_promotion  = 1U << 8U, // a pawn that reaches the back row goes on capturing as a king

        // The precedence of one capture over another. Where the rules have several, the first of these to differ decides,
        // which is the order in every rulebook. Without any, a player may choose.
        quantity_precedence = 1U << 9U,  // the number of pieces captured
        totality_precedence = 1U << 10U, // the pieces captured, a king counting as almost two: the fewer kings the better at equal count
        modality_precedence = 1U << 11U, // capturing with a king
        regality_precedence = 1U << 12U, // the number of kings captured
        priority_precedence = 1U << 13U, // the order of the captured kings, the sooner the better
        rapidity_precedence = 1U << 14U, // the order of the first captured king alone: a robustness check, which no variant states

        // The notation
        algebraic_notation = 1U << 15U,
};

[[nodiscard]] constexpr auto operator|(rule a, rule b) noexcept
        -> rule
{
        return static_cast<rule>(std::to_underlying(a) | std::to_underlying(b));
}

// The flags of a that are not in b.
[[nodiscard]] constexpr auto operator-(rule a, rule b) noexcept
        -> rule
{
        return static_cast<rule>(std::to_underlying(a) & ~unsigned{std::to_underlying(b)});
}

[[nodiscard]] constexpr auto contains(rule set, rule flag) noexcept
        -> bool
{
        return (std::to_underlying(set) & std::to_underlying(flag)) != 0;
}

// The rules of a draughts variant as its rulebook states them, each defaulting to the most common choice.
struct rules_def
{
        rule flags             = rule::none;
        int max_same_king_move = 0;

        // The notation
        char pushsep = '-';
        char jumpsep = 'x';

        [[nodiscard]] friend auto operator==(rules_def const&, rules_def const&) -> bool = default;
};

// Rules with more or fewer flags: rules::international | rule::halt_behind_king.

[[nodiscard]] constexpr auto operator|(rules_def r, rule flags) noexcept
        -> rules_def
{
        r.flags = r.flags | flags;
        return r;
}

[[nodiscard]] constexpr auto operator-(rules_def r, rule flags) noexcept
        -> rules_def
{
        r.flags = r.flags - flags;
        return r;
}

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_RULES_HPP
