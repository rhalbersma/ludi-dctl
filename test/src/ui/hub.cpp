//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/game.hpp>       // draws, goals, repetitions
#include <ludi/dctl/search.hpp>     // limits
#include <ludi/dctl/transition.hpp> // basic_successor
#include <ludi/dctl/ui/hub.hpp>     // basic_engine, engine, line, quoted, read_action, read_limits, read_seconds, time_per_action
#include <ludi/dctl/ui/pdn.hpp>     // read
#include <ludi/dctl/variant.hpp>    // variants
#include <ui/script.hpp>            // script
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_TEST_CONTEXT
#include <algorithm>                // contains, count_if
#include <chrono>                   // milliseconds
#include <cstddef>                  // ptrdiff_t, size_t
#include <format>                   // format
#include <initializer_list>         // initializer_list
#include <optional>                 // optional
#include <string>                   // string
#include <string_view>              // string_view
#include <vector>                   // vector

namespace {

using namespace ludi::dctl;

using lines = std::initializer_list<std::string>;

[[nodiscard]] auto run(lines all)
        -> std::vector<std::string>
{
        auto s = ui_suite::script(all);
        hub::engine(&s).run();
        return s.sent();
}

[[nodiscard]] auto count(std::vector<std::string> const& sent, std::string_view command)
        -> std::ptrdiff_t
{
        return std::ranges::count_if(sent, [&](std::string const& text) -> bool { return hub::line(text).command == command; });
}

[[nodiscard]] constexpr auto ms(int n)
        -> std::chrono::milliseconds
{
        return std::chrono::milliseconds(n);
}

[[nodiscard]] auto limits_of(std::string_view level)
        -> std::optional<limits>
{
        return hub::read_limits(hub::line(level));
}

// Games that the protocol has no names for.

struct russian
{
        static constexpr auto name    = std::string_view("russian");
        static constexpr auto variant = variants::russian | draws::none | repetitions{3};
};

struct italian_losing
{
        static constexpr auto name    = std::string_view("italian-losing");
        static constexpr auto variant = variants::italian | goals::misere;
};

struct canadian_breakthrough
{
        static constexpr auto name    = std::string_view("canadian-bt");
        static constexpr auto variant = variants::canadian | goals::first_king;
};

[[nodiscard]] auto other_games(lines all)
        -> std::vector<std::string>
{
        auto s = ui_suite::script(all);
        hub::basic_engine<ui_suite::script, russian, italian_losing, canadian_breakthrough>(&s).run();
        return s.sent();
}

constexpr auto initial = "pos pos=Wbbbbbbbbbbbbbbbbbbbbeeeeeeeeeewwwwwwwwwwwwwwwwwwww";

BOOST_AUTO_TEST_SUITE(Hub)

BOOST_AUTO_TEST_CASE(ALineIsACommandWithArguments)
{
        auto const l = hub::line(R"(  level moves=9  time=291.587 infinite pv="32-28 17-22" empty="" open="a b)");
        BOOST_CHECK_EQUAL(l.command, "level");
        BOOST_CHECK(l.find("moves") == "9");
        BOOST_CHECK(l.find("time") == "291.587");
        BOOST_CHECK(l.find("infinite") == "");
        BOOST_CHECK(l.find("pv") == "32-28 17-22");
        BOOST_CHECK(l.find("empty") == "");
        BOOST_CHECK(l.find("open") == "a b");
        BOOST_CHECK(not l.contains("depth"));
        BOOST_CHECK_EQUAL(hub::line("").command, "");
}

BOOST_AUTO_TEST_CASE(AValueIsQuotedWhereItHasTo)
{
        BOOST_CHECK_EQUAL(hub::quoted("frisian"), "frisian");
        BOOST_CHECK_EQUAL(hub::quoted("a b"), R"("a b")");
        BOOST_CHECK_EQUAL(hub::quoted("a=b"), R"("a=b")");
        BOOST_CHECK_EQUAL(hub::quoted(R"("a")"), "a");
        BOOST_CHECK_EQUAL(hub::quoted(""), R"("")");
}

BOOST_AUTO_TEST_CASE(SecondsAreRealNumbers)
{
        BOOST_CHECK(hub::read_seconds("1") == ms(1000));
        BOOST_CHECK(hub::read_seconds("291.587") == ms(291587));
        BOOST_CHECK(hub::read_seconds("0.05") == ms(50));
        BOOST_CHECK(hub::read_seconds(".5") == ms(500));
        BOOST_CHECK(hub::read_seconds("2.") == ms(2000));
        BOOST_CHECK(hub::read_seconds("1.23456") == ms(1234));
        BOOST_CHECK(hub::read_seconds("-3.2") == ms(0));
        BOOST_CHECK(hub::read_seconds("99999999999999") == limits::max_time);
        for (auto const* const text : {"", ".", "-", "x", "1x", "1.x", "1,5"}) {
                BOOST_TEST_CONTEXT(text)
                {
                        BOOST_CHECK(not hub::read_seconds(text));
                }
        }
}

BOOST_AUTO_TEST_CASE(ALevelLimitsTheSearch)
{
        BOOST_CHECK(limits_of("level infinite") == limits());
        BOOST_CHECK(limits_of("level depth=9") == limits{.depth = 9});
        BOOST_CHECK(limits_of("level depth=1000") == limits());
        BOOST_CHECK(limits_of("level nodes=5000") == limits{.nodes = 5000});
        BOOST_CHECK(limits_of("level move-time=1.5") == limits{.time = ms(1500)});
        BOOST_CHECK(limits_of("level moves=10 time=60") == limits{.time = ms(6000)});
        BOOST_CHECK(limits_of("level time=60") == limits{.time = ms(2000)});
        // The increment for this action comes on top of the time in the message.
        BOOST_CHECK(limits_of("level time=60 inc=1") == limits{.time = ms(3000)});
        BOOST_CHECK(not limits_of("level depth=deep"));
}

// The clock never runs out on an action, not even the last one, nor where the increment is most of the time there is.
BOOST_AUTO_TEST_CASE(AnActionLeavesSomeTime)
{
        BOOST_CHECK(hub::time_per_action(ms(10000), ms(0), 1) == ms(9000));
        BOOST_CHECK(hub::time_per_action(ms(10000), ms(0), 0) == ms(9000));
        BOOST_CHECK(hub::time_per_action(ms(1000), ms(10000), 30) == ms(900));
        BOOST_CHECK(hub::time_per_action(ms(60000), ms(1000), 30) == ms(2966));
        BOOST_CHECK(hub::time_per_action(ms(0), ms(0), 30) == ms(0));
}

BOOST_AUTO_TEST_CASE(AnActionListsWhatItCaptures)
{
        using successor   = basic_successor<variants::international>;
        auto const read   = pdn::read<variants::international>{};
        auto const pushes = successor::actions(read("W:W32:B1"));
        auto const jumps  = successor::actions(read("W:W32:B19,28"));
        BOOST_REQUIRE_EQUAL(jumps.size(), 1U);
        BOOST_CHECK_EQUAL(std::format("{:hub}", jumps[0]).substr(0, 5), "32x14");
        BOOST_CHECK(hub::read_action(jumps, "32x14x19x28") == jumps[0]);
        BOOST_CHECK(hub::read_action(jumps, "32x14x28x19") == jumps[0]);
        BOOST_CHECK(hub::read_action(jumps, std::format("{:hub}", jumps[0])) == jumps[0]);
        BOOST_CHECK(hub::read_action(pushes, "32-28"));
        for (auto const* const text : {"", "32", "32-", "32-29", "32-28x", "32-28 ", "0-28", "32-51", "32+28", "x32-28"}) {
                BOOST_TEST_CONTEXT(text)
                {
                        BOOST_CHECK_EQUAL(hub::read_action(pushes, text).has_value(), std::string_view(text) == "32-28 ");
                }
        }
        for (auto const* const text : {"32x14", "32x14x28", "32x14x28x19x20", "32x14x28x0", "32-14x28x19"}) {
                BOOST_TEST_CONTEXT(text)
                {
                        BOOST_CHECK(not hub::read_action(jumps, text));
                }
        }
}

BOOST_AUTO_TEST_CASE(AnEngineIntroducesItself)
{
        auto const sent = run({"hub", "set-param name=variant value=frisian", "set-param name=hash value=1", "init", "ping", "quit", "ping"});
        BOOST_CHECK_EQUAL(count(sent, "id"), 1);
        BOOST_CHECK_EQUAL(count(sent, "param"), 3);
        BOOST_CHECK_EQUAL(count(sent, "pong"), 1);
        BOOST_CHECK_EQUAL(count(sent, "error"), 0);
        BOOST_REQUIRE_EQUAL(sent.size(), 7U);
        BOOST_CHECK_EQUAL(sent[4], "wait");
        BOOST_CHECK_EQUAL(sent[5], "ready");
}

BOOST_AUTO_TEST_CASE(EveryVariantPlays)
{
        for (auto const* const variant : {"normal", "killer", "bt", "frisian", "losing"}) {
                BOOST_TEST_CONTEXT(variant)
                {
                        auto const sent = run({std::string("set-param name=variant value=") + variant, "set-param name=hash value=1", "init", "new-game", initial, "level depth=4", "go think", "(done)"});
                        BOOST_CHECK_EQUAL(count(sent, "info"), 4);
                        BOOST_CHECK_EQUAL(count(sent, "done"), 1);
                        BOOST_CHECK_EQUAL(count(sent, "error"), 0);
                        BOOST_CHECK(hub::line(sent.back()).contains("move"));
                        BOOST_CHECK(hub::line(sent.back()).contains("ponder"));
                }
        }
}

// It takes the capture that wins at once, and stops there.
BOOST_AUTO_TEST_CASE(AWinEndsTheSearch)
{
        constexpr auto position = "pos pos=Weeeeeeeeeeeeeeeeeeeeeeeeeeebeeeweeeeeeeeeeeeeeeeee";
        auto const sent         = run({"init", position, "go analyze", "(done)"});
        BOOST_CHECK_EQUAL(sent.back(), "done move=32x23x28");
        BOOST_CHECK_EQUAL(count(sent, "info"), 1);
        BOOST_CHECK(hub::line(sent[1]).find("score") == "999.00");
        BOOST_CHECK(hub::line(sent[1]).find("pv") == "32x23x28");
}

BOOST_AUTO_TEST_CASE(ThePositionTakesTheMovesThatFollow)
{
        // Two kings, neither of which the other can capture before or after the moves, and a black man.
        constexpr auto position = R"(pos pos=WbeeeBeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeWee moves="48-43 5-10")";
        auto const sent         = run({"init", position, "level depth=3", "go think", "(done)"});
        BOOST_CHECK_EQUAL(count(sent, "error"), 0);
        BOOST_CHECK_EQUAL(count(sent, "done"), 1);
}

BOOST_AUTO_TEST_CASE(ASearchHearsWhatIsSaid)
{
        auto const sent = run({"init", initial, "level infinite", "go think", "(info)", "ping", "(pong)", "unknown", "(info)", "stop", "(done)"});
        BOOST_CHECK_EQUAL(count(sent, "pong"), 1);
        BOOST_CHECK_EQUAL(count(sent, "done"), 1);
        BOOST_CHECK_EQUAL(count(sent, "error"), 0);
}

// The engine's own time begins with the hit: until then, a level without any time does not stop it.
BOOST_AUTO_TEST_CASE(ThePonderHitStartsTheClock)
{
        auto const sent = run({"init", initial, "level move-time=0", "go ponder", "(info depth=3)", "ping", "(pong)", "ponder-hit", "(done)"});
        BOOST_CHECK_EQUAL(count(sent, "pong"), 1);
        BOOST_CHECK_EQUAL(count(sent, "done"), 1);
        BOOST_CHECK_GT(count(sent, "info"), 1);
}

// After its answer the engine goes on by itself, says nothing of it, and does whatever it is told next.
BOOST_AUTO_TEST_CASE(AnEnginePondersInTheTimeOfTheOtherSide)
{
        for (auto const* const next : {"go think", "go analyze", initial, "new-game", "init", "stop", "ponder-hit", "level depth=2"}) {
                BOOST_TEST_CONTEXT(next)
                {
                        auto const sent = run({"set-param name=hash value=1", "init", initial, "level move-time=0", "go think", "(done)", "ping", "(pong)", next, initial, "level depth=1", "go think", "(done)"});
                        BOOST_CHECK_EQUAL(count(sent, "done"), std::string_view(next).starts_with("go") ? 3 : 2);
                        BOOST_CHECK_EQUAL(count(sent, "error"), 0);
                }
        }
}

// A search that something else comes in the place of still answers, before that.
BOOST_AUTO_TEST_CASE(WhatIsNextEndsASearch)
{
        for (auto const* const go : {"go think", "go ponder", "go analyze"}) {
                BOOST_TEST_CONTEXT(go)
                {
                        auto const sent = run({"set-param name=hash value=1", "init", initial, "level infinite", go, "(info)", "init"});
                        BOOST_CHECK_EQUAL(count(sent, "done"), 1);
                        BOOST_CHECK_EQUAL(sent.back(), "ready");
                }
        }
}

BOOST_AUTO_TEST_CASE(QuittingEndsASearch)
{
        BOOST_CHECK_EQUAL(count(run({"init", initial, "level infinite", "go ponder", "quit", "ping"}), "pong"), 0);
        BOOST_CHECK_EQUAL(count(run({"init", initial, "level infinite", "go ponder"}), "done"), 1);
}

BOOST_AUTO_TEST_CASE(NodesAndTimeEndASearch)
{
        for (auto const* const level : {"level nodes=10000", "level move-time=0.05", "level moves=1 time=0.05"}) {
                BOOST_TEST_CONTEXT(level)
                {
                        BOOST_CHECK_EQUAL(count(run({"set-param name=ponder value=false", "init", initial, level, "go think", "(done)"}), "done"), 1);
                }
        }
}

BOOST_AUTO_TEST_CASE(MistakesAreErrors)
{
        for (auto const& all : {
                     lines{"go think"},
                     lines{initial},
                     lines{"set-param name=variant value=chess", "init"},
                     lines{"set-param name=hash value=big"},
                     lines{"set-param name=ponder value=maybe"},
                     lines{"level depth=deep"},
                     lines{"init", "go think"},
                     lines{"init", "pos"},
                     lines{"init", "pos pos=W"},
                     lines{"init", "pos pos=" + std::string(51, 'e')},
                     lines{"init", "pos pos=W" + std::string(50, 'x')},
                     lines{"init", "pos pos=W" + std::string(50, 'w')},
                     lines{"init", "pos pos=W" + std::string(50, 'e'), "go think"},
                     lines{"init", std::string(initial) + " moves=32-27x"}
             }) {
                BOOST_CHECK_EQUAL(count(run(all), "error"), 1);
        }
        BOOST_CHECK_EQUAL(count(run({"hello", ""}), "error"), 0);
}

BOOST_AUTO_TEST_CASE(AnEngineNamesTheGamesItPlays)
{
        BOOST_CHECK(std::ranges::contains(run({"hub"}), R"(param name=variant value=normal type=enum values="normal killer bt frisian losing")"));
        BOOST_CHECK(std::ranges::contains(other_games({"hub"}), R"(param name=variant value=russian type=enum values="russian italian-losing canadian-bt")"));
        BOOST_CHECK_EQUAL(count(other_games({"set-param name=variant value=normal", "init"}), "error"), 1);
}

BOOST_AUTO_TEST_CASE(OtherGamesHaveTheirOwnBoardsRulesAndObjectives)
{
        auto const board = [](std::size_t side, std::size_t empty) -> std::string {
                return "pos pos=W" + std::string(side, 'b') + std::string(empty, 'e') + std::string(side, 'w');
        };
        BOOST_CHECK_EQUAL(count(other_games({"init", board(12, 8), "level depth=3", "go think", "(done)"}), "done"), 1);
        BOOST_CHECK_EQUAL(count(other_games({"set-param name=variant value=italian-losing", "init", board(12, 8), "level depth=3", "go think", "(done)"}), "done"), 1);
        BOOST_CHECK_EQUAL(count(other_games({"set-param name=variant value=canadian-bt", "init", board(30, 12), "level depth=3", "go think", "(done)"}), "done"), 1);
        BOOST_CHECK_EQUAL(count(other_games({"init", initial}), "error"), 1); // the board of another game
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
