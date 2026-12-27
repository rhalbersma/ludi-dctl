//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_CB_INTERFACE_HPP
#define LUDI_DCTL_DETAIL_UI_CB_INTERFACE_HPP

#include <array>   // array
#include <cstdint> // uint8_t

// The types and constants of version 2 of the CheckerBoard API, laid out as its functions have them.
// https://github.com/eygilbert/CheckerBoard/blob/master/cb_api_reference.htm
namespace ludi::dctl::cb {

// What is on a square: a color and a kind, or nothing.
inline constexpr auto nothing = 0;
inline constexpr auto white   = 1;
inline constexpr auto black   = 2;
inline constexpr auto man     = 4;
inline constexpr auto king    = 8;

// What a square has with a piece of that side and kind on it.
[[nodiscard]] constexpr auto piece_of(int side, int kind) noexcept
        -> int
{
        return side + kind;
}

// Whether what a square has is of that side, or of that kind.
[[nodiscard]] constexpr auto is_of(int square, int side_or_kind) noexcept
        -> bool
{
        return (static_cast<unsigned>(square) & static_cast<unsigned>(side_or_kind)) != 0;
}

inline constexpr auto board_size = 8UZ;

// By x and then y. Black starts in the rows from y = 0 up, white in those from y = 7 down.
using board = std::array<std::array<int, board_size>, board_size>;

struct coor
{
        int x;
        int y;

        [[nodiscard]] friend auto operator==(coor const&, coor const&) -> bool = default;
};

inline constexpr auto max_jumps = 12UZ;

// One route of an action.
struct move
{
        int jumps;                           // the number of pieces captured
        int newpiece;                        // what lands on the last square
        int oldpiece;                        // what leaves the first one
        coor from;                           // the first square
        coor to;                             // the last one
        std::array<coor, max_jumps> path;    // where each jump lands, from index 1 on
        std::array<coor, max_jumps> del;     // the squares of the captured pieces, in order
        std::array<int, max_jumps> delpiece; // what those are

        [[nodiscard]] friend auto operator==(move const&, move const&) -> bool = default;
};

// How a game ends for the side to move, as far as the engine knows.
enum class result : std::uint8_t
{
        draw    = 0,
        win     = 1,
        loss    = 2,
        unknown = 3,
};

// The bits of the info argument of getmove. The two above them have the unit of an incremental time control.
inline constexpr auto reset_moves          = 1U;
inline constexpr auto exact_time           = 2U;
inline constexpr auto increment_unit_shift = 2U;
inline constexpr auto increment_unit_mask  = 3U;

// The size of the buffers for a reply and for the status line, with the null character at the end.
inline constexpr auto reply_size = 1024UZ;

// The numbers of the PDN standard. CheckerBoard itself knows all but pool and thai, and takes those for games that black
// starts, with the squares of the English one.
// https://wiegerw.github.io/pdn/pdf/pdn_standard.pdf
enum class game_type : std::uint8_t
{
        english   = 21,
        italian   = 22,
        pool      = 23,
        spanish   = 24,
        russian   = 25,
        brazilian = 26,
        czech     = 29,
        thai      = 31,
};

} // namespace ludi::dctl::cb

#endif // LUDI_DCTL_DETAIL_UI_CB_INTERFACE_HPP
