//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_HUB_MATCH_HPP
#define LUDI_DCTL_DETAIL_UI_HUB_MATCH_HPP

#include <ludi/dctl/detail/game/record.hpp>                // record
#include <ludi/dctl/detail/state/basic_state.hpp>          // basic_state
#include <ludi/dctl/detail/transition/basic_successor.hpp> // basic_successor
#include <ludi/dctl/detail/ui/hub/action.hpp>              // read_action
#include <ludi/dctl/detail/ui/squares.hpp>                 // hub_token_set, read_squares
#include <ludi/dctl/detail/variant.hpp>                    // variant
#include <expected>                                        // expected, unexpected
#include <format>                                          // format
#include <ranges>                                          // split
#include <string>                                          // string
#include <string_view>                                     // string_view
#include <vector>                                          // vector

namespace ludi::dctl::hub {

// A game as far as a pos command tells it: from a position on, which need not be the first.
template<variant const& V>
struct match
{
        using state_type  = basic_state<V>;                  // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using action_type = basic_successor<V>::action_type; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        state_type start;
        std::vector<action_type> actions;
        dctl::record<state_type> record;
};

// Reads a position and a list of actions with spaces between them, or says what is wrong with them.
template<variant const& V>
[[nodiscard]] auto read_match(std::string_view position, std::string_view actions)
        -> std::expected<match<V>, std::string> // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
{
        using transition = basic_successor<V>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        auto const s = detail::read_squares<V, detail::hub_token_set>(position); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        if (not s) {
                return std::unexpected(std::format("illegal position {}", position));
        }
        auto m = match<V>{.start = *s, .actions = {}, .record = record<basic_state<V>>(*s, V.draws)}; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        for (auto const part : std::views::split(actions, ' ')) {
                auto const text = std::string_view(part);
                if (text.empty()) {
                        continue;
                }
                auto const a = read_action(transition::actions(m.record.state()), text);
                if (not a) {
                        return std::unexpected(std::format("illegal move {}", text));
                }
                m.record.make(transition(), *a);
                m.actions.push_back(*a);
        }
        return m;
}

} // namespace ludi::dctl::hub

#endif // LUDI_DCTL_DETAIL_UI_HUB_MATCH_HPP
