//          Copyright Rein Halbersma 2010-2023.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_PDN_STATE_HPP
#define LUDI_DCTL_DETAIL_UI_PDN_STATE_HPP

#include <ludi/dctl/detail/board/mask.hpp> // mask
#include <ludi/dctl/detail/state/state.hpp>
#include <ludi/dctl/detail/state/color.hpp>
#include <ludi/dctl/detail/state/most_recently_pushed_king.hpp> // most_recently_pushed_king
#include <ludi/dctl/detail/state/piece.hpp>
#include <ludi/dctl/detail/state/position/legal.hpp>         // is_legal
#include <ludi/dctl/detail/ui/basic_token_set.hpp>           // basic_token_set, is_letter
#include <ludi/dctl/detail/ui/color.hpp>                     // read_color, write_color
#include <ludi/dctl/detail/ui/scanner.hpp>                   // scanner
#include <ludi/dctl/detail/util/type_traits.hpp>             // board_t, rules_t, set_t, square_t
#include <ludi/dctl/detail/variant.hpp>                      // variant
#include <ludi/geom/board.hpp>                               // contains
#include <ludi/geom/labels.hpp>                              // from_algebraic, from_numeric, to_numeric
#include <ludi/geom/point.hpp>                               // point
#include <xstd/misc/type_traits/conditional_data_member.hpp> // XSTD_NO_UNIQUE_ADDRESS
#include <array>                                             // array
#include <cstddef>                                           // size_t
#include <format>                                            // format_to
#include <iterator>                                          // back_inserter
#include <stdexcept>                                         // invalid_argument, out_of_range
#include <string>                                            // string, to_string
#include <string_view>                                       // string_view
#include <type_traits>                                       // conditional_t
#include <utility>                                           // to_underlying
#include <variant>                                           // monostate

namespace ludi::dctl::pdn {

struct token_set :
        public basic_token_set<'B', 'W', '.'>
{
        static constexpr auto king   = 'K';
        static constexpr auto colon  = ':';
        static constexpr auto comma  = ',';
        static constexpr auto hyphen = '-'; // a range of squares, from the first through the last
        static constexpr auto dot    = '.';
        static constexpr auto count  = '^'; // the moves in a row a king has made, after its square
};

namespace detail {

// Reads a FEN along the grammar of PDN 3.0, which has the squares of a side by number, as ranges too, or by letter and digit.
// https://wiegerw.github.io/pdn/pdf/pdn_standard.pdf, chapter 10
template<class State, class Token>
class fen_reader
{
        using rules_type  = rules_t<State>;
        using board_type  = board_t<State>;
        using mask_type   = mask<board_type>;
        using set_type    = set_t<mask_type>;
        using square_type = square_t<mask_type>;
        using pushed_king = std::conditional_t<rules_type::is_restricted_king_move, most_recently_pushed_king<rules_type, board_type>, std::monostate>;

        dctl::detail::scanner m_text;
        // Empty by default: with an initializer here, MSVC 19.44 at /O2 nulls the pointer in m_text.
        std::array<std::array<set_type, 2>, 2> m_pieces;
        [[XSTD_NO_UNIQUE_ADDRESS]] pushed_king m_pushed_king = {}; // NOLINT(readability-redundant-member-init)

        [[nodiscard]] constexpr auto accept(char ch)
                -> bool
        {
                if (m_text.peek() != ch) {
                        return false;
                }
                m_text.next();
                return true;
        }

        [[nodiscard]] constexpr auto read_color()
                -> color
        {
                auto const ch = m_text.next();
                if (ch != Token::black and ch != Token::white) {
                        throw std::invalid_argument("a FEN has a color first, and after each colon");
                }
                return dctl::read_color<Token>(ch);
        }

        [[nodiscard]] constexpr auto read_number()
                -> std::size_t
        {
                if (not is_digit(m_text.peek())) {
                        throw std::invalid_argument("a FEN has a square after each comma, K and hyphen");
                }
                return m_text.template number<std::size_t>();
        }

        [[nodiscard]] static constexpr auto is_digit(char ch) noexcept
                -> bool
        {
                return '0' <= ch and ch <= '9';
        }

        // The square of a letter and a number.
        [[nodiscard]] constexpr auto read_algebraic()
                -> square_type
        {
                auto const file = std::string(1, m_text.next());
                auto const p    = ludi::geom::from_algebraic(file + std::to_string(read_number()));
                if (not ludi::geom::contains(board_type::spec, p)) {
                        throw std::out_of_range("a FEN names a square that the board does not play on");
                }
                return square_type(p);
        }

        // One square, or a range of them, and all that is on it.
        constexpr void read_squares(color c)
        {
                auto& set = m_pieces[std::to_underlying(c)][std::to_underlying(accept(Token::king) ? piece::king : piece::pawn)];
                if (dctl::detail::is_letter(m_text.peek())) {
                        set |= read_algebraic();
                        return;
                }
                auto const to_square = [](std::size_t n) -> square_type { return square_type(ludi::geom::from_numeric(board_type::spec, n)); };
                auto const first     = read_number();
                auto const last      = accept(Token::hyphen) ? read_number() : first;
                if (last < first) {
                        throw std::invalid_argument("a FEN has the squares of a range in order");
                }
                for (auto n = first; n <= last; ++n) {
                        set |= to_square(n);
                }
                if constexpr (rules_type::is_restricted_king_move) {
                        if (accept(Token::count)) {
                                m_pushed_king.set(c, to_square(first), static_cast<int>(read_number()));
                        }
                }
        }

        [[nodiscard]] constexpr auto is_end_of_side() const
                -> bool
        {
                return m_text.empty() or m_text.peek() == Token::colon or m_text.peek() == Token::dot;
        }

        [[nodiscard]] constexpr auto make_state(color to_move) const
                -> State
        {
                if (not is_legal<board_type>(m_pieces[0][0], m_pieces[1][0], m_pieces[0][1], m_pieces[1][1])) {
                        throw std::invalid_argument("a FEN has at most one piece on a square, and no pawn where it promotes");
                }
                auto const position = typename State::position_type({m_pieces[0][0], m_pieces[1][0], m_pieces[0][1], m_pieces[1][1]});
                if constexpr (rules_type::is_restricted_king_move) {
                        return {position, to_move, m_pushed_king};
                } else {
                        return {position, to_move};
                }
        }

public:
        constexpr explicit fen_reader(std::string_view fen) noexcept
                : m_text(fen)
        {}

        [[nodiscard]] constexpr auto operator()()
                -> State
        {
                if (m_text.empty()) {
                        return make_state(color::black);
                }
                auto const to_move = read_color();
                while (accept(Token::colon)) {
                        // A side without pieces has no more than its color, or not even that.
                        if (is_end_of_side()) {
                                continue;
                        }
                        auto const c = read_color();
                        if (is_end_of_side()) {
                                continue;
                        }
                        read_squares(c);
                        while (accept(Token::comma)) {
                                read_squares(c);
                        }
                }
                static_cast<void>(accept(Token::dot));
                if (not m_text.empty()) {
                        throw std::invalid_argument("a FEN has nothing after its squares");
                }
                return make_state(to_move);
        }
};

} // namespace detail

// The state of a FEN, or an exception where it is not one: std::invalid_argument, or std::out_of_range for a square that is
// not on the board. An empty text is an empty board.
template<variant const& V, class Token = token_set>
struct read
{
        constexpr auto operator()(std::string_view s) const
                -> state<V> // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        {
                return detail::fen_reader<state<V>, Token>(s)(); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        }
};

template<class Token = token_set>
struct write
{
        template<class State>
        constexpr auto operator()(State const& s) const
        {
                using board_type = board_t<State>;

                auto text = std::string();
                text += write_color<Token>(s.to_move()); // side to move
                for (auto i = 0; i < 2; ++i) {
                        auto const c = i ? color::white : color::black;
                        if (not s.pieces(c).empty()) {
                                text += Token::colon;                        // colon
                                text += Token::color[std::to_underlying(c)]; // color tag
                        }
                        auto const bb = s.pieces(c);
                        auto n        = static_cast<std::size_t>(0);
                        for (auto const sq : bb) {
                                if (s.pieces(king_c)[sq]) {
                                        text += Token::king; // king tag
                                }
                                std::format_to(std::back_inserter(text), "{}", ludi::geom::to_numeric(board_type::spec, static_cast<ludi::geom::point>(sq))); // square number
                                if constexpr (rules_t<State>::is_restricted_king_move) {
                                        if (auto const& k = s.pushed_king(); k.count(c) != 0 and k.square(c) == sq) {
                                                std::format_to(std::back_inserter(text), "{}{}", Token::count, k.count(c));
                                        }
                                }
                                if (++n != bb.size()) {       // still pieces remaining
                                        text += Token::comma; // comma separator
                                }
                        }
                }
                return text;
        }
};

} // namespace ludi::dctl::pdn

#endif // LUDI_DCTL_DETAIL_UI_PDN_STATE_HPP
