#ifndef LUDI_DCTL_DETAIL_UI_PDN_ACTION_HPP
#define LUDI_DCTL_DETAIL_UI_PDN_ACTION_HPP

//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/detail/board/mask.hpp>        // basic_mask
#include <ludi/dctl/detail/state/basic_state.hpp> // basic_state
#include <ludi/dctl/detail/state/piece.hpp>       // occup_c
#include <ludi/dctl/detail/ui/pdn/game_type.hpp>  // capture_separator, is_algebraic
#include <ludi/dctl/detail/ui/routes.hpp>         // route, routes
#include <ludi/dctl/detail/ui/scanner.hpp>        // scanner
#include <ludi/dctl/detail/util/type_traits.hpp>  // board_t, rules_t, square_t
#include <ludi/dctl/detail/variant.hpp>           // variant
#include <ludi/geom/board.hpp>                    // contains
#include <ludi/geom/labels.hpp>                   // from_algebraic, from_numeric, to_algebraic, to_numeric
#include <ludi/geom/point.hpp>                    // point
#include <algorithm>                              // all_of, any_of, equal, find, for_each
#include <cstddef>                                // ptrdiff_t, size_t
#include <cstdlib>                                // abs
#include <optional>                               // nullopt, optional
#include <span>                                   // span
#include <stdexcept>                              // logic_error
#include <string>                                 // string, to_string
#include <string_view>                            // string_view
#include <vector>                                 // vector

namespace ludi::dctl::pdn {
namespace detail {

using ludi::geom::point;

// The way a piece goes along a route.
struct path
{
        std::vector<point> landings; // between two captures: where it turns, or else right behind the piece captured
        std::vector<point> crossed;  // every square that it comes over, or lands on
};

// Finds the paths of a route. A king may have several where captures along ranks and files are allowed.
template<class State>
class path_finder
{
        using rules_type = rules_t<State>;
        using board_type = board_t<State>;

        State const& m_state;
        std::vector<point> m_captured = {}; // NOLINT(readability-redundant-member-init)
        point m_from                  = {}; // NOLINT(readability-redundant-member-init)
        point m_dest                  = {}; // NOLINT(readability-redundant-member-init)
        path m_path                   = {}; // NOLINT(readability-redundant-member-init)
        std::vector<path> m_paths     = {}; // NOLINT(readability-redundant-member-init)

        [[nodiscard]] static constexpr auto sign(int n) noexcept
                -> int
        {
                return static_cast<int>(n > 0) - static_cast<int>(n < 0);
        }

        // From one square to the next in the direction of another one, or no step at all where that is in none.
        [[nodiscard]] static constexpr auto direction(point from, point to) noexcept
                -> point
        {
                auto const files = to.file - from.file;
                auto const ranks = to.rank - from.rank;
                if (files != 0 and ranks != 0) {
                        return std::abs(files) == std::abs(ranks) ? point{.file = sign(files), .rank = sign(ranks)} : point{.file = 0, .rank = 0};
                }
                // Along a rank or a file it goes over the squares between, which are not played.
                auto const size = rules_type::is_orthogonal_jumps ? 2 : 0;
                return {.file = size * sign(files), .rank = size * sign(ranks)};
        }

        [[nodiscard]] static constexpr auto next(point p, point dir) noexcept
                -> point
        {
                return {.file = p.file + dir.file, .rank = p.rank + dir.rank};
        }

        // With so many pieces captured.
        [[nodiscard]] auto is_empty(point p, std::size_t num_captured) const
                -> bool
        {
                if (not ludi::geom::contains(board_type::spec, p)) {
                        return false;
                }
                if (p == m_from and not rules_type::is_occupied_origin) {
                        return true;
                }
                if constexpr (rules_type::is_passing_capture) {
                        if (auto const last = m_captured.begin() + static_cast<std::ptrdiff_t>(num_captured); std::ranges::find(m_captured.begin(), last, p) != last) {
                                return true;
                        }
                }
                return not m_state.pieces(occup_c).contains(square_t<basic_mask<board_type>>(p));
        }

        void find(point from, std::size_t num_captured) // NOLINT(misc-no-recursion): one capture after the other
        {
                auto const captured = m_captured[num_captured];
                auto const dir      = direction(from, captured);
                if (dir == point{.file = 0, .rank = 0}) {
                        return;
                }
                auto const undo = m_path.crossed.size();
                auto p          = next(from, dir);
                for (; p != captured and is_empty(p, num_captured); p = next(p, dir)) {
                        m_path.crossed.push_back(p);
                }
                if (p == captured) {
                        land(dir, num_captured + 1);
                }
                m_path.crossed.resize(undo);
        }

        void land(point dir, std::size_t num_captured) // NOLINT(misc-no-recursion): one capture after the other
        {
                auto const is_last = num_captured == m_captured.size();
                auto const first   = next(m_captured[num_captured - 1], dir);
                auto const land_on = [&](point p) -> void {
                        m_path.crossed.push_back(p);
                        if (is_last) {
                                if (p == m_dest) {
                                        m_paths.push_back(m_path);
                                }
                        } else if (p == first or direction(p, m_captured[num_captured]) != dir) {
                                m_path.landings.push_back(p);
                                find(p, num_captured);
                                m_path.landings.pop_back();
                        }
                };
                if constexpr (rules_type::is_long_ranged_king and not rules_type::is_land_behind_piece) {
                        for (auto p = first; is_empty(p, num_captured); p = next(p, dir)) {
                                land_on(p);
                        }
                } else if (is_empty(first, num_captured)) {
                        land_on(first);
                }
        }

public:
        explicit path_finder(State const& s) noexcept
                : m_state(s)
        {}

        [[nodiscard]] auto operator()(auto const& route)
                -> std::vector<path>
        {
                m_captured.clear();
                std::ranges::for_each(route.captured, [&](auto sq) -> void { m_captured.push_back(static_cast<point>(sq)); });
                m_from = static_cast<point>(route.action.from());
                m_dest = static_cast<point>(route.action.dest());
                m_path = {};
                m_paths.clear();
                if (not m_captured.empty()) {
                        find(m_from, 0);
                }
                return m_paths;
        }
};

// The squares of an action by number or by letter, or none where one of them is not on the board.
template<class Board>
[[nodiscard]] auto read_squares(std::string_view text)
        -> std::vector<point>
{
        auto result = std::vector<point>();
        auto scan   = dctl::detail::scanner(text);
        while (not scan.empty()) {
                auto const is_named = 'a' <= scan.peek() and scan.peek() <= 'z' and scan.peek() != 'x';
                auto const file     = is_named ? std::string(1, scan.next()) : std::string();
                auto const number   = scan.template number<std::size_t>();
                try {
                        auto const p = is_named ? ludi::geom::from_algebraic(file + std::to_string(number)) : ludi::geom::from_numeric(Board::spec, number);
                        if (not ludi::geom::contains(Board::spec, p)) {
                                return {};
                        }
                        result.push_back(p);
                } catch (std::logic_error const&) {
                        return {};
                }
                if (auto const ch = scan.peek(); ch == '-' or ch == 'x' or ch == ':') {
                        scan.next();
                }
        }
        return result;
}

// Whether a text has the first and the last square of an action.
[[nodiscard]] auto has_ends(auto const& a, std::span<point const> squares)
        -> bool
{
        return static_cast<point>(a.from()) == squares.front() and static_cast<point>(a.dest()) == squares.back();
}

// Whether a piece comes over the squares, in that order.
[[nodiscard]] inline auto is_along(path const& p, std::span<point const> squares)
        -> bool
{
        auto first = p.crossed.begin();
        return std::ranges::all_of(squares, [&](point sq) -> bool {
                first = std::ranges::find(first, p.crossed.end(), sq);
                if (first == p.crossed.end()) {
                        return false;
                }
                ++first;
                return true;
        });
}

} // namespace detail

// The action that a text such as 32-28, 28x19, 47x33x24x13x36 or a3b4 stands for, or nullopt where the rules have none, or more
// than one. The squares between are those where the piece lands, or else any that it comes over, and may be left out where the
// action is clear without.
template<variant const& V>
[[nodiscard]] auto read_action(basic_state<V> const& s, std::string_view text) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
{
        using state_type  = basic_state<V>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using action_type = decltype(dctl::detail::routes(s))::value_type::action_type;

        auto result        = std::optional<action_type>();
        auto const squares = detail::read_squares<board_t<state_type>>(text);
        if (squares.size() < 2) {
                return result;
        }
        auto const between = std::span(squares).subspan(1, squares.size() - 2);
        auto const all     = dctl::detail::routes(s);
        auto paths         = detail::path_finder<state_type>(s);

        // The one action with a path that will do, or nullopt where there is none, or more than one.
        auto const find = [&](auto const& will_do) -> std::optional<action_type> {
                auto found = std::optional<action_type>();
                for (auto const& r : all) {
                        if (found == r.action or not detail::has_ends(r.action, squares) or not(between.empty() or std::ranges::any_of(paths(r), will_do))) {
                                continue;
                        }
                        if (found) {
                                return std::nullopt;
                        }
                        found = r.action;
                }
                return found;
        };
        // One path may come over all the squares where another lands.
        result = find([&](auto const& p) -> bool { return std::ranges::equal(p.landings, between); });
        if (not result) {
                result = find([&](auto const& p) -> bool { return detail::is_along(p, between); });
        }
        return result;
}

// Writes an action by its first and its last square, and with every landing between them where another one has the same.
template<variant const& V>
[[nodiscard]] auto write_action(basic_state<V> const& s, auto const& a) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        -> std::string
{
        using state_type = basic_state<V>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using board_type = board_t<state_type>;

        auto squares   = std::vector{static_cast<ludi::geom::point>(a.from()), static_cast<ludi::geom::point>(a.dest())};
        auto const all = dctl::detail::routes(s);
        if (std::ranges::any_of(all, [&](auto const& r) -> bool { return detail::has_ends(r.action, squares) and r.action != a; })) {
                auto paths = detail::path_finder<state_type>(s);
                for (auto const& r : all) {
                        if (r.action != a) {
                                continue;
                        }
                        if (auto const found = paths(r); not found.empty()) {
                                squares.insert_range(squares.begin() + 1, found.front().landings);
                                break;
                        }
                }
        }
        auto text = std::string();
        for (auto const sq : squares) {
                if (not text.empty()) {
                        text += a.is_jump() ? capture_separator(V) : '-'; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                }
                text += is_algebraic(V) ? ludi::geom::to_algebraic(sq) : std::to_string(ludi::geom::to_numeric(board_type::spec, sq)); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        }
        return text;
}

} // namespace ludi::dctl::pdn

#endif // LUDI_DCTL_DETAIL_UI_PDN_ACTION_HPP
