//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_HUB_PLAYER_HPP
#define LUDI_DCTL_DETAIL_UI_HUB_PLAYER_HPP

#include <ludi/dctl/detail/action/format.hpp>              // IWYU pragma: keep; formatter
#include <ludi/dctl/detail/game/record.hpp>                // record
#include <ludi/dctl/detail/search/iteration.hpp>           // iteration
#include <ludi/dctl/detail/search/limits.hpp>              // limits
#include <ludi/dctl/detail/search/score.hpp>               // in_men
#include <ludi/dctl/detail/search/search_thread.hpp>       // search_thread
#include <ludi/dctl/detail/state/basic_state.hpp>          // basic_state, initial_state
#include <ludi/dctl/detail/transition/basic_successor.hpp> // basic_successor
#include <ludi/dctl/detail/ui/hub/match.hpp>               // read_match
#include <ludi/dctl/detail/variant.hpp>                    // variant
#include <chrono>                                          // duration
#include <cstddef>                                         // size_t
#include <format>                                          // format
#include <optional>                                        // nullopt, optional
#include <string>                                          // string
#include <string_view>                                     // string_view
#include <utility>                                         // move

namespace ludi::dctl::hub {

// The state of a game of one variant, and the search that chooses an action in it. Whatever changes the game or the hash table
// has the search end first.
template<variant const& V>
class player
{
        using state_type  = basic_state<V>;     // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using transition  = basic_successor<V>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using action_type = transition::action_type;

        record<state_type> m_game;
        search_thread<state_type, V.goals> m_search; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        [[nodiscard]] static auto info(iteration<action_type> const& i)
                -> std::string
        {
                constexpr auto mega = 1e6;
                auto const seconds  = std::chrono::duration<double>(i.total_time).count();
                auto const nodes    = static_cast<double>(i.total_nodes);

                auto line = std::string();
                for (auto const& a : i.actions) {
                        line += std::format("{}{:hub}", line.empty() ? "" : " ", a);
                }
                return std::format(
                        R"(info depth={} mean-depth={:.1f} score={:.2f} nodes={} time={:.3f} nps={:.1f} pv="{}")",
                        i.depth, i.mean_depth, detail::search::in_men<state_type>(i.value), i.total_nodes, seconds, seconds > 0 ? nodes / seconds / mega : 0.0, line
                );
        }

public:
        [[nodiscard]] explicit player(std::size_t hash_size)
                : m_game(initial_state<V>(), V.draws) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        {
                m_search.resize_hash(hash_size);
        }

        void new_game()
        {
                m_search.clear_hash();
        }

        // Takes over the game that a list of actions, with spaces between them, makes from a position. Where either of
        // the two is not right, the game stays as it was, and the return value says what is wrong.
        [[nodiscard]] auto set_state(std::string_view position, std::string_view actions)
                -> std::optional<std::string>
        {
                m_search.stop();
                auto m = read_match<V>(position, actions); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                if (not m) {
                        return std::move(m).error();
                }
                m_game = std::move(m)->record;
                return std::nullopt;
        }

        // Starts the search for an action, and returns what is wrong if it cannot. It sends what it finds at each depth, and then the
        // answer to a go command. After that it goes on in the time of the other side, if it may.
        [[nodiscard]] auto go(limits l, bool is_playing, bool is_pondering, bool can_ponder, auto send)
                -> std::optional<std::string>
        {
                m_search.stop();
                auto const actions = transition::actions(m_game.state());
                if (actions.empty()) {
                        return "the side to move has no moves";
                }
                // A game does not wait for the score of the only action there is.
                if (is_playing and actions.size() == 1) {
                        l.depth = 1;
                }
                auto const on_end = [this, send, can_ponder, any = actions[0]](iteration<action_type> const& found, bool was_stopped) -> std::optional<record<state_type>> {
                        // Where the goals have ended the game, there is no line, and any action will do.
                        auto const best = found.actions.empty() ? any : found.actions[0];
                        auto answer     = std::format("done move={:hub}", best);
                        if (found.actions.size() > 1) {
                                answer += std::format(" ponder={:hub}", found.actions[1]);
                        }
                        send(answer);
                        if (was_stopped or not can_ponder or m_search.is_pondering()) {
                                return std::nullopt;
                        }
                        auto next = m_game;
                        next.make(transition(), best);
                        return next;
                };
                m_search.go(transition(), m_game, l, is_pondering, [send](auto const& i) -> void { send(info(i)); }, on_end);
                return std::nullopt;
        }

        // The other side has played the move that was expected.
        void ponder_hit() noexcept
        {
                m_search.ponder_hit();
        }

        // Has the search answer soon.
        void stop() noexcept
        {
                m_search.request_stop();
        }
};

} // namespace ludi::dctl::hub

#endif // LUDI_DCTL_DETAIL_UI_HUB_PLAYER_HPP
