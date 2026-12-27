//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_SEARCH_SEARCH_THREAD_HPP
#define LUDI_DCTL_DETAIL_SEARCH_SEARCH_THREAD_HPP

#include <ludi/dctl/detail/game/goals.hpp>    // goals
#include <ludi/dctl/detail/game/record.hpp>   // record
#include <ludi/dctl/detail/search/limits.hpp> // limits
#include <ludi/dctl/detail/search/search.hpp> // search
#include <atomic>                             // atomic, memory_order_relaxed
#include <cstddef>                            // size_t
#include <optional>                           // nullopt, optional
#include <stop_token>                         // stop_token
#include <thread>                             // jthread
#include <utility>                            // move

namespace ludi::dctl {

// Searches in a thread of its own, one game at a time, so that the thread that starts a search is free at once to hear what comes
// next. It knows nothing of whoever that comes from: any protocol, and any graphical interface, can start and stop it.
template<class State, goals G = goals::standard>
class search_thread
{
        search<State, G> m_search;
        std::atomic<bool> m_is_pondering = false;
        std::jthread m_thread; // the last one, which ends before the others are gone

public:
        // Searches the present state of a game, after it has stopped the search before. The two functions are called in the thread of
        // the search. On_iteration takes what was found at each depth. On_end takes what was found at last, and whether the search was
        // told to stop. If it returns another game, that is searched too, until it is told to stop: the state that the other side has
        // to think about. What that finds stays in the hash table, for the search that follows.
        //
        // A search that is pondering has no limits until ponder_hit.
        void go(auto transition, record<State> game, limits const& l, bool is_pondering, auto on_iteration, auto on_end)
        {
                stop();
                m_is_pondering.store(is_pondering, std::memory_order_relaxed);
                m_thread = std::jthread([this, l, transition = std::move(transition), game = std::move(game), on_iteration = std::move(on_iteration), on_end = std::move(on_end)](std::stop_token const& ending) mutable -> void {
                        auto const found                  = m_search.go(transition, game, l, ending, on_iteration, &m_is_pondering);
                        std::optional<record<State>> next = on_end(found, ending.stop_requested());
                        if (next) {
                                static_cast<void>(m_search.go(transition, *next, limits(), ending, [](auto const&) -> void {}));
                        }
                });
        }

        // Searches a game for the time of the other side only.
        void ponder(auto transition, record<State> game)
        {
                go(std::move(transition), std::move(game), limits(), false, [](auto const&) -> void {}, [](auto const&, bool) -> std::optional<record<State>> { return std::nullopt; });
        }

        // The other side has played the move that was expected.
        void ponder_hit() noexcept
        {
                m_is_pondering.store(false, std::memory_order_relaxed);
        }

        [[nodiscard]] auto is_pondering() const noexcept
                -> bool
        {
                return m_is_pondering.load(std::memory_order_relaxed);
        }

        // Has the search end soon, and does not wait for that.
        void request_stop() noexcept
        {
                m_thread.request_stop();
        }

        // Has the search end, and returns when it has.
        void stop()
        {
                if (m_thread.joinable()) {
                        m_thread.request_stop();
                        m_thread.join();
                }
        }

        // A power of two of sets, each of which holds four results.
        void resize_hash(std::size_t num_sets)
        {
                stop();
                m_search.resize_hash(num_sets);
        }

        void clear_hash()
        {
                stop();
                m_search.clear_hash();
        }
};

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_SEARCH_SEARCH_THREAD_HPP
