//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_SQUARES_HPP
#define LUDI_DCTL_DETAIL_UI_SQUARES_HPP

#include <ludi/dctl/detail/board/mask.hpp>           // basic_mask
#include <ludi/dctl/detail/state/basic_state.hpp>    // basic_state, variant_board
#include <ludi/dctl/detail/state/color.hpp>          // black_c, color
#include <ludi/dctl/detail/state/piece.hpp>          // empty_c, king_c
#include <ludi/dctl/detail/state/position/legal.hpp> // is_legal
#include <ludi/dctl/detail/ui/basic_token_set.hpp>   // basic_token_set
#include <ludi/dctl/detail/util/type_traits.hpp>     // set_t, square_t
#include <ludi/dctl/detail/variant.hpp>              // variant
#include <cstddef>                                   // size_t
#include <optional>                                  // nullopt, optional
#include <string>                                    // string
#include <string_view>                               // string_view
#include <type_traits>                               // remove_cvref_t

namespace ludi::dctl::detail {

// The characters that the protocols have for the sides, the pieces and an empty square.
using hub_token_set = basic_token_set<'B', 'W', 'e'>;
using dxp_token_set = basic_token_set<'Z', 'W', 'e'>;

// Reads a state from the side to move and then a character for every square, in the order of their numbers. There is none
// where the text has another length or another character, or a position that the rules do not allow.
template<variant const& V, class Token>
[[nodiscard]] auto read_squares(std::string_view text)
        -> std::optional<basic_state<V>> // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
{
        using board_type = variant_board<V>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using mask_type  = basic_mask<board_type>;
        using set_type   = set_t<mask_type>;

        if (text.size() != 1 + board_type::squares() or (text[0] != Token::black and text[0] != Token::white)) {
                return std::nullopt;
        }
        auto const to_move = text[0] == Token::black ? color::black : color::white;

        auto black_pawns = set_type();
        auto white_pawns = set_type();
        auto black_kings = set_type();
        auto white_kings = set_type();
        for (auto n = 1UZ; n < text.size(); ++n) {
                auto const sq = square_t<mask_type>(board_type::from_numeric(n));
                switch (text[n]) {
                        case Token::pawns[0]:
                                black_pawns |= sq;
                                break;
                        case Token::pawns[1]:
                                white_pawns |= sq;
                                break;
                        case Token::kings[0]:
                                black_kings |= sq;
                                break;
                        case Token::kings[1]:
                                white_kings |= sq;
                                break;
                        case Token::empty:
                                break;
                        default:
                                return std::nullopt;
                }
        }
        if (not is_legal<board_type>(black_pawns, white_pawns, black_kings, white_kings)) {
                return std::nullopt;
        }
        return basic_state<V>({black_pawns, white_pawns, black_kings, white_kings}, to_move); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
}

// Writes a state as read_squares reads it.
template<class Token>
[[nodiscard]] auto write_squares(auto const& s)
        -> std::string
{
        using board_type = std::remove_cvref_t<decltype(s)>::board_type;
        using mask_type  = basic_mask<board_type>;

        auto const piece_of = [&](std::size_t n) -> char {
                auto const sq = square_t<mask_type>(board_type::from_numeric(n));
                if (s.pieces(empty_c).contains(sq)) {
                        return Token::empty;
                }
                auto const& tokens = s.pieces(king_c).contains(sq) ? Token::kings : Token::pawns;
                return s.pieces(black_c).contains(sq) ? tokens[0] : tokens[1];
        };

        auto text = std::string(1, s.to_move() == color::black ? Token::black : Token::white);
        for (auto n = 1UZ; n <= board_type::squares(); ++n) {
                text += piece_of(n);
        }
        return text;
}

} // namespace ludi::dctl::detail

#endif // LUDI_DCTL_DETAIL_UI_SQUARES_HPP
