//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_CB_POSITION_HPP
#define LUDI_DCTL_DETAIL_UI_CB_POSITION_HPP

#include <ludi/dctl/detail/board/board.hpp>          // board
#include <ludi/dctl/detail/board/mask.hpp>           // basic_mask
#include <ludi/dctl/detail/state/basic_state.hpp>    // basic_state, variant_board
#include <ludi/dctl/detail/state/color.hpp>          // black_c, color, white_c
#include <ludi/dctl/detail/state/piece.hpp>          // king_c, pawn_c
#include <ludi/dctl/detail/state/position/legal.hpp> // is_legal
#include <ludi/dctl/detail/ui/cb/game.hpp>           // game
#include <ludi/dctl/detail/ui/cb/interface.hpp>      // black, board, king, man, nothing, white
#include <ludi/dctl/detail/ui/cb/squares.hpp>        // num_squares, renumber, to_coor
#include <ludi/dctl/detail/ui/scanner.hpp>           // scanner
#include <ludi/dctl/detail/util/type_traits.hpp>     // set_t, square_t
#include <cstddef>                                   // size_t
#include <format>                                    // format
#include <optional>                                  // nullopt, optional
#include <string>                                    // string
#include <string_view>                               // string_view

namespace ludi::dctl::cb {

// The square of a board array that has a number on the board of a variant.
[[nodiscard]] constexpr auto at(auto& b, dctl::board const& spec, int number)
        -> auto&
{
        auto const c = to_coor(spec, number);
        return b.at(static_cast<std::size_t>(c.x)).at(static_cast<std::size_t>(c.y));
}

// A board array with a side to move, which need not be a position that the rules allow.
struct position
{
        board squares = {}; // NOLINT(readability-redundant-member-init)
        int to_move   = black;

        [[nodiscard]] friend auto operator==(position const&, position const&) -> bool = default;
};

// The state of a position, or nullopt where that is not one of the game.
template<game G>
[[nodiscard]] auto to_state(position const& p)
        -> std::optional<basic_state<G::variant>> // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
{
        using board_type = variant_board<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using mask_type  = basic_mask<board_type>;
        using set_type   = set_t<mask_type>;

        if (p.to_move != black and p.to_move != white) {
                return std::nullopt;
        }
        auto black_pawns = set_type();
        auto white_pawns = set_type();
        auto black_kings = set_type();
        auto white_kings = set_type();
        for (auto n = 1; n <= num_squares; ++n) {
                auto const sq = square_t<mask_type>(board_type::from_numeric(static_cast<std::size_t>(n)));
                switch (at(p.squares, G::variant.board, n)) {
                        case piece_of(black, man):
                                black_pawns |= sq;
                                break;
                        case piece_of(white, man):
                                white_pawns |= sq;
                                break;
                        case piece_of(black, king):
                                black_kings |= sq;
                                break;
                        case piece_of(white, king):
                                white_kings |= sq;
                                break;
                        case nothing:
                                break;
                        default:
                                return std::nullopt;
                }
        }
        if (not is_legal<board_type>(black_pawns, white_pawns, black_kings, white_kings)) {
                return std::nullopt;
        }
        return basic_state<G::variant>({black_pawns, white_pawns, black_kings, white_kings}, p.to_move == black ? color::black : color::white); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
}

template<game G>
[[nodiscard]] auto to_position(basic_state<G::variant> const& s) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        -> position
{
        using board_type = variant_board<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using mask_type  = basic_mask<board_type>;

        auto result = position{.to_move = s.to_move() == color::black ? black : white};
        for (auto n = 1; n <= num_squares; ++n) {
                auto const sq = square_t<mask_type>(board_type::from_numeric(static_cast<std::size_t>(n)));
                auto& square  = at(result.squares, G::variant.board, n);
                if (s.pieces(black_c, pawn_c).contains(sq)) {
                        square = piece_of(black, man);
                } else if (s.pieces(white_c, pawn_c).contains(sq)) {
                        square = piece_of(white, man);
                } else if (s.pieces(black_c, king_c).contains(sq)) {
                        square = piece_of(black, king);
                } else if (s.pieces(white_c, king_c).contains(sq)) {
                        square = piece_of(white, king);
                }
        }
        return result;
}

namespace detail {

[[nodiscard]] constexpr auto read_color(dctl::detail::scanner& scan)
        -> std::optional<int>
{
        switch (scan.next()) {
                case 'B':
                        return black;
                case 'W':
                        return white;
                default:
                        return std::nullopt;
        }
}

// Reads the pieces of one side, 21,22,K2, up to those of the next, and returns whether they are right.
template<game G>
[[nodiscard]] auto read_pieces(dctl::detail::scanner& scan, int side, board& squares)
        -> bool
{
        while (not scan.empty() and scan.peek() != ':' and scan.peek() != '.') {
                auto const is_king = scan.peek() == 'K';
                if (is_king) {
                        scan.next();
                }
                auto const number = scan.template number<int>();
                if (number < 1 or num_squares < number) {
                        return false;
                }
                at(squares, G::variant.board, renumber(G::type, number)) = piece_of(side, is_king ? king : man);
                if (scan.peek() == ',') {
                        scan.next();
                }
        }
        return true;
}

} // namespace detail

// Reads the FEN of a position with the numbers that CheckerBoard has for the squares, B:W21,22:B1,K2. It asks for a position
// that no game has, B:W1:B, to see what an engine can do, so what the rules allow does not matter here.
template<game G>
[[nodiscard]] auto read_fen(std::string_view text)
        -> std::optional<position>
{
        auto scan          = dctl::detail::scanner(text);
        auto const to_move = detail::read_color(scan);
        if (not to_move) {
                return std::nullopt;
        }
        auto result = position{.to_move = *to_move};
        while (scan.peek() == ':') {
                scan.next();
                auto const side = detail::read_color(scan);
                if (not side or not detail::read_pieces<G>(scan, *side, result.squares)) {
                        return std::nullopt;
                }
        }
        if (scan.peek() == '.') {
                scan.next();
        }
        return scan.empty() ? std::optional(result) : std::nullopt;
}

// Writes a position as read_fen reads it.
template<game G>
[[nodiscard]] auto write_fen(position const& p)
        -> std::string
{
        auto const pieces = [&](int side) -> std::string {
                auto text = std::string();
                for (auto n = 1; n <= num_squares; ++n) {
                        auto const square = at(p.squares, G::variant.board, renumber(G::type, n));
                        if (is_of(square, side)) {
                                text += std::format("{}{}{}", text.empty() ? "" : ",", is_of(square, king) ? "K" : "", n);
                        }
                }
                return text;
        };
        return std::format("{}:W{}:B{}", p.to_move == black ? 'B' : 'W', pieces(white), pieces(black));
}

} // namespace ludi::dctl::cb

#endif // LUDI_DCTL_DETAIL_UI_CB_POSITION_HPP
