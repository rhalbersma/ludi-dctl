#ifndef LUDI_DCTL_DETAIL_UI_PDN_LINE_HPP
#define LUDI_DCTL_DETAIL_UI_PDN_LINE_HPP

//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/detail/state/basic_state.hpp>          // basic_state, initial_state
#include <ludi/dctl/detail/transition/basic_successor.hpp> // basic_successor
#include <ludi/dctl/detail/ui/pdn/action.hpp>              // read_action, write_action
#include <ludi/dctl/detail/ui/pdn/game.hpp>                // change, game, ply, turn
#include <ludi/dctl/detail/ui/pdn/game_type.hpp>           // game_type
#include <ludi/dctl/detail/ui/pdn/state.hpp>               // read, write
#include <ludi/dctl/detail/variant.hpp>                    // variant
#include <optional>                                        // optional
#include <string>                                          // string
#include <variant>                                         // get_if
#include <vector>                                          // vector

namespace ludi::dctl::pdn {

// The actions of a game from its first position on.
template<variant const& V>
struct line
{
        static constexpr auto const& variant = V; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        using state_type  = basic_state<V>;                  // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using action_type = basic_successor<V>::action_type; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        state_type start = initial_state<V>(); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        std::vector<action_type> actions;
        std::string rest = {}; // where the line stops short: the text of what cannot be played next, or is not clear // NOLINT(readability-redundant-member-init)
};

// Plays the actions of a game as far as the rules allow, without its variations. A change of the position ends the line too.
// Throws std::invalid_argument or std::out_of_range where the FEN tag has no position.
template<variant const& V>
[[nodiscard]] auto read_line(game const& g)
        -> line<V> // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
{
        auto result = line<V>(); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        if (auto const fen = g.find("FEN"); fen) {
                result.start = read<V>()(*fen); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        }
        auto s = result.start;
        for (auto const& i : g.items) {
                if (auto const* const c = std::get_if<change>(&i.value)) {
                        result.rest = c->text;
                        break;
                }
                auto const* const p = std::get_if<ply>(&i.value);
                if (p == nullptr) {
                        continue;
                }
                auto const a = read_action<V>(s, p->action); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                if (not a) {
                        result.rest = p->action;
                        break;
                }
                result.actions.push_back(*a);
                s.make(*a);
        }
        return result;
}

// A game of a line, with the tags that go with its variant and its first position: GameType and FEN. The others, such as those
// of the players and the result, are for the caller to add.
template<class Line>
[[nodiscard]] auto to_game(Line const& l)
        -> game
{
        static constexpr auto const& V = Line::variant;

        auto result = game();
        if (auto const type = game_type(V); type) {
                result.tags.push_back({.name = "GameType", .value = *type});
        }
        if (l.start != initial_state<V>()) { // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                result.tags.push_back({.name = "FEN", .value = write<>()(l.start)});
        }
        auto s = l.start;
        auto t = turn{.number = 1, .is_second = s.to_move() != V.setup.first_to_move};
        for (auto const& a : l.actions) {
                auto const is_numbered = not t.is_second or result.items.empty();
                result.items.push_back({ply{.turn = is_numbered ? std::optional(t) : std::nullopt, .action = write_action<V>(s, a), .strength = {}}}); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                s.make(a);
                t = {.number = t.number + (t.is_second ? 1 : 0), .is_second = not t.is_second};
        }
        return result;
}

} // namespace ludi::dctl::pdn

#endif // LUDI_DCTL_DETAIL_UI_PDN_LINE_HPP
