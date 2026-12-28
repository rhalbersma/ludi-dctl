//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/game.hpp>       // record
#include <ludi/dctl/search.hpp>     // iteration, limits, search_thread, stopper
#include <ludi/dctl/state.hpp>      // state, initial_state
#include <ludi/dctl/transition.hpp> // successor
#include <ludi/dctl/variant.hpp>    // variants
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_CHECK_GE
#include <atomic>                   // atomic
#include <chrono>                   // milliseconds
#include <cstddef>                  // size_t
#include <optional>                 // nullopt, optional
#include <semaphore>                // binary_semaphore
#include <stop_token>               // stop_source

namespace {

using namespace ludi::dctl;

using state     = ludi::dctl::state<variants::checkers>;
using successor = ludi::dctl::successor<variants::checkers>;
using game      = record<state>;
using found     = iteration<successor::action_type>;

constexpr auto num_sets = 1024UZ;

// Has the test hear of the search going on: a depth is a while after the one before.
struct progress
{
        std::binary_semaphore has_begun = std::binary_semaphore(0);
        std::binary_semaphore has_ended = std::binary_semaphore(0);
        std::atomic<int> num_depths     = 0;
        bool was_stopped                = false;
        int depth                       = 0;

        [[nodiscard]] auto on_iteration()
        {
                return [this](found const&) -> void {
                        if (++num_depths == 2) {
                                has_begun.release();
                        }
                };
        }

        [[nodiscard]] auto on_end()
        {
                return [this](found const& f, bool b) -> std::optional<game> {
                        was_stopped = b;
                        depth       = f.depth;
                        has_ended.release();
                        return std::nullopt;
                };
        }
};

// Counts how often the search asks for actions.
struct counting : successor
{
        std::atomic<std::size_t>* num_asked;

        [[nodiscard]] auto actions(state const& s) const
        {
                num_asked->fetch_add(1);
                num_asked->notify_one();
                return successor::actions(s);
        }
};

[[nodiscard]] auto start()
        -> game
{
        return {initial_state<variants::checkers>(), variants::checkers.draws};
}

BOOST_AUTO_TEST_SUITE(SearchThread)

BOOST_AUTO_TEST_CASE(AStopperStopsAtItsLimits)
{
        constexpr auto max_nodes = 10UZ;
        constexpr auto look      = 1024UZ; // at the clock

        auto const ending = std::stop_source();
        auto nodes        = stopper(ending.get_token(), {.nodes = max_nodes});
        BOOST_CHECK(not nodes(max_nodes - 1));
        BOOST_CHECK(nodes(max_nodes));

        auto time = stopper(ending.get_token(), {.time = std::chrono::milliseconds::zero()});
        BOOST_CHECK(not time(look - 1));
        BOOST_CHECK(time(look));

        auto is_pondering = std::atomic<bool>(true);
        auto both         = stopper(ending.get_token(), {.nodes = max_nodes, .time = std::chrono::milliseconds::zero()}, &is_pondering);
        BOOST_CHECK(not both(look));
        is_pondering = false;
        BOOST_CHECK(both(look));

        auto none = stopper(ending.get_token(), {});
        BOOST_CHECK(not none(look));
        std::stop_source(ending).request_stop(); // which shares its state, as the one here is const
        BOOST_CHECK(none(1));
}

BOOST_AUTO_TEST_CASE(ASearchEndsAtItsLimits)
{
        auto p = progress();
        auto t = search_thread<state>();
        t.resize_hash(num_sets);
        t.go(successor(), start(), {.depth = 4}, false, p.on_iteration(), p.on_end());
        p.has_ended.acquire();
        BOOST_CHECK(not p.was_stopped);
        BOOST_CHECK_EQUAL(p.num_depths, 4);
        BOOST_CHECK_EQUAL(p.depth, 4);
}

BOOST_AUTO_TEST_CASE(ASearchEndsWhenToldTo)
{
        auto p = progress();
        auto t = search_thread<state>();
        t.resize_hash(num_sets);
        t.stop(); // of which there is none
        t.request_stop();
        t.go(successor(), start(), limits(), false, p.on_iteration(), p.on_end());
        p.has_begun.acquire();
        t.stop();
        BOOST_CHECK(p.was_stopped);
        BOOST_CHECK_GE(p.depth, 2);
}

BOOST_AUTO_TEST_CASE(APonderHitGivesASearchItsLimits)
{
        auto p = progress();
        auto t = search_thread<state>();
        t.resize_hash(num_sets);
        t.go(successor(), start(), {.time = std::chrono::milliseconds::zero()}, true, p.on_iteration(), p.on_end());
        p.has_begun.acquire();
        BOOST_CHECK(t.is_pondering());
        t.ponder_hit();
        BOOST_CHECK(not t.is_pondering());
        p.has_ended.acquire();
        BOOST_CHECK(not p.was_stopped);
}

// What on_end returns is searched until the next thing to do.
BOOST_AUTO_TEST_CASE(ASearchGoesOnInTheTimeOfTheOtherSide)
{
        auto num_asked = std::atomic<std::size_t>(0);
        auto has_ended = std::binary_semaphore(0);
        auto t         = search_thread<state>();
        auto const s   = counting{{}, &num_asked};
        t.resize_hash(num_sets);
        t.go(s, start(), {.depth = 1}, false, [](found const&) -> void {}, [&](found const& f, bool) -> std::optional<game> {
                auto next = start();
                next.make(successor(), f.actions.at(0));
                num_asked = 0;
                has_ended.release();
                return next; });
        has_ended.acquire();
        num_asked.wait(0);
        t.clear_hash(); // which ends it
        auto const n = num_asked.load();

        num_asked = 0;
        t.ponder(s, start());
        num_asked.wait(0);
        t.stop();
        BOOST_CHECK_GE(n, 1);
        BOOST_CHECK_GE(num_asked.load(), 1);
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
