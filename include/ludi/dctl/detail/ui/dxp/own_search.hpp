//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_OWN_SEARCH_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_OWN_SEARCH_HPP

#include <ludi/dctl/detail/game/record.hpp>          // record
#include <ludi/dctl/detail/search/iteration.hpp>     // iteration
#include <ludi/dctl/detail/search/limits.hpp>        // limits
#include <ludi/dctl/detail/search/search_thread.hpp> // search_thread
#include <ludi/dctl/detail/search/table.hpp>         // num_sets
#include <ludi/dctl/detail/state/state.hpp>          // state
#include <ludi/dctl/detail/transition/successor.hpp> // successor
#include <ludi/dctl/detail/ui/hub/limits.hpp>        // level, to_limits
#include <ludi/dctl/detail/variant.hpp>              // variant
#include <cstdint>                                   // uint64_t
#include <optional>                                  // optional
#include <utility>                                   // move
#include <vector>                                    // vector

namespace ludi::dctl::dxp {

// What finds the actions of an engine: the search of this library. Another one has the same functions.
template<variant const& V>
class own_search
{
        using state_type  = state<V>;     // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using transition  = successor<V>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using action_type = transition::action_type;

        search_thread<state_type, V.goals> m_search; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

public:
        // The hash table has a size in MiB.
        [[nodiscard]] explicit own_search(std::uint64_t mebibytes)
        {
                m_search.resize_hash(dctl::detail::search::num_sets(mebibytes));
        }

        void new_game()
        {
                m_search.clear_hash();
        }

        // Starts the search for an action in a game, which is a start and some actions. On_end is called in another thread, with the
        // action, and with whether the search was told to stop. If it returns another game, the search goes on with that, until it is
        // told to stop.
        void go(state_type const& /* start */, std::vector<action_type> const& /* line */, record<state_type> const& game, hub::level const& l, auto on_end)
        {
                auto const actions = transition::actions(game.state());
                auto limits        = hub::to_limits(l);
                if (actions.size() == 1) {
                        limits.depth = 1;
                }
                auto const finish = [any = actions[0], on_end = std::move(on_end)](iteration<action_type> const& found, bool was_stopped) mutable -> std::optional<record<state_type>> {
                        return on_end(found.actions.empty() ? any : found.actions[0], was_stopped);
                };
                m_search.go(transition(), game, limits, false, [](auto const&) -> void {}, finish);
        }

        // Searches in the time of the other side.
        void ponder(record<state_type> const& game)
        {
                m_search.ponder(transition(), game);
        }

        // Has the search end, and returns when it has.
        void stop()
        {
                m_search.stop();
        }
};

} // namespace ludi::dctl::dxp

#endif // LUDI_DCTL_DETAIL_UI_DXP_OWN_SEARCH_HPP
