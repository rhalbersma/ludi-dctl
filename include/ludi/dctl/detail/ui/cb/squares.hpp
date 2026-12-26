//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_CB_SQUARES_HPP
#define LUDI_DCTL_DETAIL_UI_CB_SQUARES_HPP

#include <ludi/dctl/detail/board/board.hpp>     // board
#include <ludi/dctl/detail/ui/cb/interface.hpp> // coor, game_type
#include <ludi/geom/played.hpp>                 // played

namespace ludi::dctl::cb {

inline constexpr auto num_squares = 32;
inline constexpr auto row_squares = 4;

// CheckerBoard lays every board out with a playable square at x = 0 and y = 0. It shows the boards that have a light one
// there in a mirror, so that on those x runs the other way with respect to the numbers of a board.
[[nodiscard]] constexpr auto is_mirrored(dctl::board const& b) noexcept
        -> bool
{
        return b.played == ludi::geom::played::odd;
}

// The coordinates of a square, from its number on a board, and back.

[[nodiscard]] constexpr auto to_coor(dctl::board const& b, int number) noexcept
        -> coor
{
        auto const y      = (number - 1) / row_squares;
        auto const column = (number - 1) % row_squares;
        return {.x = (2 * (is_mirrored(b) ? column : row_squares - 1 - column)) + (y % 2), .y = y};
}

[[nodiscard]] constexpr auto to_number(dctl::board const& b, coor c) noexcept
        -> int
{
        auto const column = is_mirrored(b) ? c.x / 2 : row_squares - 1 - (c.x / 2);
        return (row_squares * c.y) + column + 1;
}

// The number that the texts of CheckerBoard have for a square, from its number on a board. It is its own inverse. The
// Spanish board is numbered from the other end, and the Czech one row by row from there.
[[nodiscard]] constexpr auto renumber(game_type t, int number) noexcept
        -> int
{
        if (t == game_type::spanish) {
                return num_squares + 1 - number;
        }
        if (t == game_type::czech) {
                auto const row = (number - 1) / row_squares;
                return num_squares - row_squares - (2 * row_squares * row) + number;
        }
        return number;
}

} // namespace ludi::dctl::cb

#endif // LUDI_DCTL_DETAIL_UI_CB_SQUARES_HPP
