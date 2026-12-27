//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_CB_MOVES_HPP
#define LUDI_DCTL_DETAIL_UI_CB_MOVES_HPP

#include <ludi/dctl/detail/state/basic_state.hpp> // basic_state, variant_board
#include <ludi/dctl/detail/state/color.hpp>       // color
#include <ludi/dctl/detail/state/piece.hpp>       // king_c, piece
#include <ludi/dctl/detail/ui/cb/game.hpp>        // game
#include <ludi/dctl/detail/ui/cb/interface.hpp>   // black, coor, king, man, max_jumps, move, reply_size, white
#include <ludi/dctl/detail/ui/cb/position.hpp>    // read_fen, to_state
#include <ludi/dctl/detail/ui/routes.hpp>         // routes
#include <ludi/dctl/detail/ui/cb/squares.hpp>     // renumber, to_coor, to_number
#include <ludi/geom/labels/numeric.hpp>           // to_numeric
#include <ludi/geom/point.hpp>                    // point
#include <algorithm>                              // all_of, any_of, contains, none_of
#include <cstddef>                                // size_t
#include <cstdlib>                                // abs
#include <format>                                 // format, format_to
#include <iterator>                               // back_inserter
#include <optional>                               // nullopt, optional
#include <ranges>                                 // iota
#include <span>                                   // span
#include <string>                                 // string
#include <string_view>                            // string_view
#include <vector>                                 // vector

namespace ludi::dctl::cb {
namespace detail {

[[nodiscard]] constexpr auto sign(int n) noexcept
        -> int
{
        return static_cast<int>(n > 0) - static_cast<int>(n < 0);
}

// Where a piece lands that comes from a square, captures one piece and goes on to capture the next. A king may land on any
// square beyond the first, of which one is on a diagonal with the next: unless that is straight on, there is no other.
[[nodiscard]] constexpr auto landing(coor from, coor captured, coor next) noexcept
        -> coor
{
        auto const dx = sign(captured.x - from.x);
        auto const dy = sign(captured.y - from.y);
        auto result   = coor{.x = captured.x + dx, .y = captured.y + dy};
        while (std::abs(next.x - result.x) != std::abs(next.y - result.y)) {
                result = {.x = result.x + dx, .y = result.y + dy};
        }
        return result;
}

template<game G>
[[nodiscard]] auto square_coor(auto sq)
        -> coor
{
        auto const number = ludi::geom::to_numeric(variant_board<G::variant>::spec, static_cast<ludi::geom::point>(sq)); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        return to_coor(G::variant.board, static_cast<int>(number));
}

} // namespace detail

// A route as CheckerBoard has it. There are at most twelve pieces to capture.
template<game G>
[[nodiscard]] auto to_move(basic_state<G::variant> const& s, auto const& r) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        -> move
{
        auto const own   = s.to_move() == color::black ? black : white;
        auto const other = s.to_move() == color::black ? white : black;
        auto const kind  = [](piece p) -> int { return p == piece::king ? king : man; };

        auto m = move{
                .jumps    = static_cast<int>(r.captured.size()),
                .newpiece = piece_of(own, kind(r.action.into())),
                .oldpiece = piece_of(own, kind(r.action.with())),
                .from     = detail::square_coor<G>(r.action.from()),
                .to       = detail::square_coor<G>(r.action.dest()),
                .path     = {},
                .del      = {},
                .delpiece = {}
        };
        for (auto i = 0UZ; i < r.captured.size(); ++i) {
                m.del.at(i)      = detail::square_coor<G>(r.captured[i]);
                m.delpiece.at(i) = piece_of(other, s.pieces(king_c).contains(r.captured[i]) ? king : man);
        }
        // The place of the last landing, where the array has it, is that of the action.
        m.path.front() = m.from;
        for (auto i = 1UZ; i < r.captured.size(); ++i) {
                m.path.at(i) = detail::landing(m.path.at(i - 1), m.del.at(i - 1), m.del.at(i));
        }
        if (r.captured.size() < max_jumps) {
                m.path.at(r.captured.size()) = m.to;
        }
        return m;
}

// Every route of every action of a state.
template<game G>
[[nodiscard]] auto moves(basic_state<G::variant> const& s) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        -> std::vector<move>
{
        auto result = std::vector<move>();
        for (auto const& r : dctl::detail::routes(s)) {
                result.push_back(to_move<G>(s, r));
        }
        return result;
}

// CheckerBoard has no room for more moves, or for more jumps in one.
inline constexpr auto max_moves        = 64UZ;
inline constexpr auto max_listed_jumps = 11;

// Whether two moves leave the same position.
[[nodiscard]] inline auto is_same_result(move const& a, move const& b)
        -> bool
{
        auto const captured = [](move const& m) -> std::span<coor const> { return std::span(m.del).first(static_cast<std::size_t>(m.jumps)); };
        return a.from == b.from and a.to == b.to and a.newpiece == b.newpiece and a.jumps == b.jumps and
               std::ranges::all_of(captured(a), [&](coor c) -> bool { return std::ranges::contains(captured(b), c); });
}

// The answer to a get movelist command, or nullopt where CheckerBoard could not read it.
template<game G>
[[nodiscard]] auto write_moves(std::vector<move> const& all)
        -> std::optional<std::string>
{
        if (all.size() > max_moves or std::ranges::any_of(all, [](move const& m) -> bool { return m.jumps > max_listed_jumps; })) {
                return std::nullopt;
        }
        auto const number = [](coor c) -> int { return renumber(G::type, to_number(G::variant.board, c)); };

        auto text = std::format("movelist {}", all.size());
        for (auto const& m : all) {
                std::format_to(std::back_inserter(text), "{}{},{},{},{},{}", text.ends_with(';') ? "" : ",", m.jumps, m.oldpiece, m.newpiece, number(m.from), number(m.to));
                for (auto const i : std::views::iota(0UZ, static_cast<std::size_t>(m.jumps))) {
                        std::format_to(std::back_inserter(text), ",{},{},{}", number(m.path.at(i + 1)), number(m.del.at(i)), m.delpiece.at(i));
                }
                text += ';';
        }
        return text.size() < reply_size ? std::optional(text) : std::nullopt;
}

// The answer to a get movelist command for the position of a FEN. Where there is no room for every route, it has one of each
// action.
template<game G>
[[nodiscard]] auto list_moves(std::string_view fen)
        -> std::optional<std::string>
{
        auto const p = read_fen<G>(fen);
        if (not p) {
                return std::nullopt;
        }
        // CheckerBoard asks for a side without pieces, in a position that no game has, to see if there is an answer.
        if (std::ranges::none_of(p->squares, [&](auto const& file) -> bool { return std::ranges::any_of(file, [&](int square) -> bool { return is_of(square, p->to_move); }); })) {
                return write_moves<G>({});
        }
        auto const s = to_state<G>(*p);
        if (not s) {
                return std::nullopt;
        }
        auto const all = moves<G>(*s);
        if (auto const text = write_moves<G>(all); text) {
                return text;
        }
        auto distinct = std::vector<move>();
        for (auto const& m : all) {
                if (std::ranges::none_of(distinct, [&](move const& other) -> bool { return is_same_result(m, other); })) {
                        distinct.push_back(m);
                }
        }
        return write_moves<G>(distinct);
}

} // namespace ludi::dctl::cb

#endif // LUDI_DCTL_DETAIL_UI_CB_MOVES_HPP
