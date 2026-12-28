//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_GAME_DRAWS_HPP
#define LUDI_DCTL_DETAIL_GAME_DRAWS_HPP

#include <array>   // array
#include <cstdint> // uint8_t

namespace ludi::dctl {

// Who has to have a king on the main diagonal.
enum class main_diagonal : std::uint8_t
{
        anyone,
        lone_king,
        other_side,
};

// How long a side has to win against a lone king, with so many pieces, of which at least so many kings. A state can belong to
// more than one such endgame, each with a count of its own.
struct endgame
{
        int num_pieces = 0; // at most
        int min_pieces = 0;
        int min_kings  = 0;
        int max_moves  = 0; // of both sides together

        main_diagonal held_by = main_diagonal::anyone; // or else it is no such endgame
        bool is_exclusive     = false;                 // whether the limit on reversible moves does not hold meanwhile
        bool is_until_won     = false;                 // whether the count goes on once there is only one king left on each side

        [[nodiscard]] friend auto operator==(endgame const&, endgame const&) -> bool = default;
};

// How long the material may stay the same, once there are no more than so many pieces, with a king on each side.
struct balance
{
        int num_pieces = 0;
        int max_moves  = 0; // of both sides together, those by pawns included

        [[nodiscard]] friend auto operator==(balance const&, balance const&) -> bool = default;
};

inline constexpr auto max_endgames = 3UZ;

// When a game ends undecided. That is a choice of its own, next to the rules, the board, the setup and the goals: a tournament may
// have other draws than the rulebook. Left at 0, a number is no limit.
struct draws_def
{
        int max_repetitions      = 0;     // how often the same state may occur, the last time ending the game
        int max_reversible_moves = 0;     // of both sides together, by kings and without a capture
        int max_side_pieces      = 0;     // with more pieces on either side, there is no limit on reversible moves
        bool is_lone_kings_draw  = false; // one king each, where neither can capture or has to give itself up

        std::array<endgame, max_endgames> endgames = {}; // NOLINT(readability-redundant-member-init)

        // By the number of pieces, the fewest first.
        std::array<balance, 2> balances = {}; // NOLINT(readability-redundant-member-init)

        [[nodiscard]] friend auto operator==(draws_def const&, draws_def const&) -> bool = default;
};

// Those of the rulebooks, and none at all.
namespace draws {

inline constexpr auto none = draws_def{};

// Annex 1 of https://www.fmjd.org/downloads/FMJD_Annexes_2024_8-sig.pdf
inline constexpr auto international = draws_def{
        .max_repetitions      = 3,  // 6.1
        .max_reversible_moves = 50, // 6.2
        .endgames             = {
                endgame{.num_pieces = 2, .min_kings = 1, .max_moves = 10},                                                       // 6.4
                endgame{.num_pieces = 3, .min_kings = 1, .max_moves = 32},                                                       // 6.3, which goes on when a piece is taken
                endgame{.num_pieces = 3, .min_pieces = 3, .min_kings = 1, .max_moves = 10, .held_by = main_diagonal::lone_king}, // 6.3
        },
};

// It says nothing of repetition. The seven moves of two kings are to win in, so a king given up on the last of them comes too late.
// https://www.frisiandraughts.com/spagina/104/7/rules-of-the-game.html
inline constexpr auto frisian = draws_def{
        .is_lone_kings_draw = true,
        .endgames           = {endgame{.num_pieces = 2, .min_kings = 2, .max_moves = 14, .is_until_won = true}},
};

// http://www.usacheckers.com/rulesofcheckers.php
// Each side counts its own previous 40 moves, so both have to have made them.
inline constexpr auto checkers = draws_def{.max_repetitions = 3, .max_reversible_moves = 80}; // 1.32.1, 1.32.2

// The edition of January 2025; that of 2008 asked for a fourth repetition. The 40 moves of each side also ask for a king on
// each side, which there is when both have moved nothing but kings.
// https://www.federdama.org/cms/index.php/federazione-1/statuti-e-regolamenti/regolamento-tecnico
inline constexpr auto italian = draws_def{.max_repetitions = 3, .max_reversible_moves = 80}; // 1.1.9.3, 1.1.10.4

// Article 6, paragraph by paragraph. The second does not say whose 15 moves it counts. We take them to be of each side, as in
// the other two: else those would never be reached. The third gives three kings 15 moves each against a lone king off the main
// diagonal, which come to an end no sooner than those of the second.
// http://www.damweb.cz/pravidla/cdfull.html
inline constexpr auto czech = draws_def{
        .max_repetitions      = 3,  // 6.1
        .max_reversible_moves = 30, // 6.2, 6.3
        .endgames             = {
                endgame{.num_pieces = 2, .min_kings = 1, .max_moves = 10},                                      // 6.4
                endgame{.num_pieces = 3, .min_kings = 3, .max_moves = 10, .held_by = main_diagonal::lone_king}, // 6.4
        },
};

// The 15 moves of three kings against one, 8.3, come to an end no sooner than those of 8.4.
// https://www.fmjd.org/downloads/64cb/Official_Rules_of_the_game_in_64_classic_draughts.pdf
inline constexpr auto russian = draws_def{
        .max_repetitions      = 3,  // 8.2
        .max_reversible_moves = 30, // 8.3, 8.4
        .endgames             = {
                endgame{.num_pieces = 2, .min_kings = 1, .max_moves = 10},                                                       // 8.7
                endgame{.num_pieces = 3, .min_pieces = 3, .min_kings = 1, .max_moves = 10, .held_by = main_diagonal::lone_king}, // 8.6
        },
        .balances = {
                balance{.num_pieces = 5, .max_moves = 60},  // 8.5
                balance{.num_pieces = 7, .max_moves = 120}, // 8.5
        },
};

// The same rulebook, which has other captures for the Brazilian version, but no other draws.
inline constexpr auto brazilian = russian;

// The edition of April 2026, for Portuguese draughts, which it says are also Spanish. Three kings of which one holds the main
// diagonal, the "river", have 12 moves to capture the lone king, and the limit of 20 moves does not hold meanwhile.
// https://www.fmjd.org/sections/pt/Portuguese%20-%20Spanish%20Draughts_Rules_2026_EN%20.pdf
inline constexpr auto spanish = draws_def{
        .max_repetitions      = 3,                                                                                                                       // 5.3, 9.7
        .max_reversible_moves = 40,                                                                                                                      // 3.8(b)
        .max_side_pieces      = 4,                                                                                                                       // 3.8(b)
        .endgames             = {endgame{.num_pieces = 3, .min_kings = 3, .max_moves = 24, .held_by = main_diagonal::other_side, .is_exclusive = true}}, // 3.8(a)
};

// The weaker side is to say that it starts to count its own moves, which we take it to do as soon as it can. Rule 26 goes on
// through moves by pawns, and has 20 moves after a capture or a promotion. We have it start again with 30, as elsewhere.
// https://web.archive.org/web/20200605152217/http://americanpoolcheckers.us/index.php/history/apca-tournament-rules-of-play
inline constexpr auto pool = draws_def{
        .max_repetitions      = 3,  // 26
        .max_reversible_moves = 60, // 26
        .endgames             = {
                endgame{.num_pieces = 3, .min_kings = 3, .max_moves = 26},                                      // 27
                endgame{.num_pieces = 3, .min_kings = 3, .max_moves = 10, .held_by = main_diagonal::lone_king}, // 28
        },
};

} // namespace draws

// How often a state may occur, for draws | repetitions{3}. With 0 there is no limit.
struct repetitions
{
        int max_repetitions = 0;
};

[[nodiscard]] constexpr auto operator|(draws_def d, repetitions r) noexcept
        -> draws_def
{
        d.max_repetitions = r.max_repetitions;
        return d;
}

struct endgames_t
{};

// The draws against a lone king, for draws - endgames. They are no disadvantage where a side wants to lose its pieces.
inline constexpr auto endgames = endgames_t{};

[[nodiscard]] constexpr auto operator-(draws_def d, endgames_t /* tag */) noexcept
        -> draws_def
{
        d.is_lone_kings_draw = false;
        d.endgames           = {};
        return d;
}

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_GAME_DRAWS_HPP
