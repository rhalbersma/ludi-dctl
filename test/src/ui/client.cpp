//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/game.hpp>       // record
#include <ludi/dctl/state.hpp>      // initial_state, state
#include <ludi/dctl/transition.hpp> // successor
#include <ludi/dctl/ui/dxp.hpp>     // engine, tally
#include <ludi/dctl/ui/hub.hpp>     // client, prepare
#include <ludi/dctl/variant.hpp>    // variants
#include <ui/script.hpp>            // script
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_REQUIRE_EQUAL
#include <chrono>                   // seconds
#include <format>                   // format
#include <future>                   // promise
#include <initializer_list>         // initializer_list
#include <optional>                 // nullopt, optional
#include <stdexcept>                // runtime_error
#include <string>                   // string
#include <string_view>              // string_view
#include <utility>                  // in_place
#include <vector>                   // vector

namespace {

namespace dxp      = ludi::dctl::dxp;
namespace hub      = ludi::dctl::hub;
namespace variants = ludi::dctl::variants;

using ui_suite::script;
using lines = std::vector<std::string>;

// What goes over both lines, when an engine with one script follows a program with another.
struct bridged
{
        lines to_engine;
        lines to_program;
        lines failures;
        dxp::tally tally;

        bridged(std::initializer_list<std::string> engine_says, std::initializer_list<std::string> program_says)
        {
                using search_type = hub::client<variants::international, script>;

                auto engine  = script(engine_says);
                auto program = script(program_says);
                {
                        auto const fail = [this](std::string_view text) -> void { failures.emplace_back(text); };
                        auto const log  = [](std::string_view) -> void {};
                        auto e          = dxp::engine<variants::international, script, search_type>(&program, "Ludi", log, false, std::in_place, &engine, fail);
                        tally           = e.follow();
                }
                to_engine  = engine.sent();
                to_program = program.sent();
        }
};

[[nodiscard]] auto request(std::string_view rest)
        -> std::string
{
        return std::format("R01{:<32}{}", "Program", rest);
}

[[nodiscard]] auto position()
        -> std::string
{
        return std::format("{:hub}", ludi::dctl::initial_state<variants::international>());
}

[[nodiscard]] auto complaint_of(std::initializer_list<std::string> engine_says, std::string_view variant)
        -> std::string
{
        auto engine = script(engine_says);
        try {
                return "ready: " + hub::prepare(engine, variant);
        } catch (std::runtime_error const& e) {
                return e.what();
        }
}

BOOST_AUTO_TEST_SUITE(HubClient)

BOOST_AUTO_TEST_CASE(PreparesAnEngine)
{
        auto engine = script({"id name=Scan version=3.1", "param name=variant value=normal type=enum values=\"normal bt\"", "param name=threads value=1 type=int", "wait", "ready"});
        BOOST_CHECK_EQUAL(hub::prepare(engine, "bt", {{"threads", "2"}, {"book", "my book"}}), "Scan");
        BOOST_CHECK(engine.sent() == (lines{"hub", "set-param name=variant value=bt", "set-param name=threads value=2", "set-param name=book value=\"my book\"", "init"}));
}

BOOST_AUTO_TEST_CASE(PreparesAnEngineOfOneVariant)
{
        auto engine = script({"wait", "ready"});
        BOOST_CHECK_EQUAL(hub::prepare(engine, "normal"), "Hub engine");
        BOOST_CHECK(engine.sent() == (lines{"hub", "init"}));
}

BOOST_AUTO_TEST_CASE(SaysWhyAnEngineDoesNotPlay)
{
        BOOST_CHECK_EQUAL(complaint_of({"wait", "ready"}, "frisian"), "the engine does not play frisian, but normal");
        BOOST_CHECK_EQUAL(complaint_of({"wait"}, "normal"), "the engine has ended");
        BOOST_CHECK_EQUAL(complaint_of({"wait", "error message=\"no weights\"", "ready"}, "normal"), "the engine says: no weights");
}

BOOST_AUTO_TEST_CASE(FollowsAGame)
{
        auto const b = bridged(
                {"(go think)", "info depth=1", "done move=32-28", "(go think)", "done move=28x19x23", "(quit)"},
                {request("W001002A"), "(M)", "M0001192300", "(M)", "E00"}
        );
        BOOST_CHECK(b.failures.empty());
        BOOST_REQUIRE_EQUAL(b.to_engine.size(), 8);
        BOOST_CHECK_EQUAL(b.to_engine[0], "new-game");
        BOOST_CHECK_EQUAL(b.to_engine[1], std::format(R"(pos pos={} moves="")", position()));
        BOOST_CHECK_EQUAL(b.to_engine[2], "level moves=2 time=60.000");
        BOOST_CHECK_EQUAL(b.to_engine[3], "go think");
        BOOST_CHECK_EQUAL(b.to_engine[4], std::format(R"(pos pos={} moves="32-28 19-23")", position()));
        BOOST_CHECK(b.to_engine[5].starts_with("level moves=1 time="));
        BOOST_CHECK_EQUAL(b.to_engine[7], "quit");
        BOOST_REQUIRE_EQUAL(b.to_program.size(), 4);
        BOOST_CHECK(b.to_program[1].starts_with('M') and b.to_program[1].ends_with("322800"));
        BOOST_CHECK(b.to_program[2].starts_with('M') and b.to_program[2].ends_with("28190123"));
        BOOST_CHECK(b.tally == dxp::tally{.unfinished = 1});
}

BOOST_AUTO_TEST_CASE(DoesNotSayHowManyMovesAreLeftWithoutALimit)
{
        auto const b = bridged({"(go think)", "done move=32-28", "(quit)"}, {request("W000000A"), "(M)"});
        BOOST_CHECK_EQUAL(b.to_engine.at(2), "level time=0.000");
}

BOOST_AUTO_TEST_CASE(StopsAnEngineWhenTheGameEnds)
{
        // The second answer is to nothing.
        auto const b = bridged({"(go think)", "(stop)", "done move=32-28", "done move=32-28", "(quit)"}, {request("W001075A"), "E00"});
        BOOST_CHECK(b.failures.empty());
        BOOST_CHECK_EQUAL(b.to_program.size(), 2);
        BOOST_CHECK_EQUAL(b.to_program.back(), "E00");
}

// What goes wrong when it is to search from the start.
[[nodiscard]] auto failure_of(std::initializer_list<std::string> engine_says)
        -> std::string
{
        using state_type  = ludi::dctl::state<variants::international>;
        using action_type = ludi::dctl::successor<variants::international>::action_type;
        using record_type = ludi::dctl::record<state_type>;

        auto const start = ludi::dctl::initial_state<variants::international>();
        auto engine      = script(engine_says);
        auto failure     = std::promise<std::string>();
        auto c           = hub::client<variants::international, script>(&engine, [&](std::string_view text) -> void { failure.set_value(std::string(text)); });
        c.go(start, {}, record_type(start, variants::international.draws), {.time = std::chrono::seconds(1)}, [](std::optional<action_type> const&, bool) -> std::optional<record_type> { return std::nullopt; });
        return failure.get_future().get();
}

BOOST_AUTO_TEST_CASE(ReportsAnIllegalMove)
{
        BOOST_CHECK_EQUAL(failure_of({"(go think)", "done move=1-2", "(quit)"}), "the engine makes an illegal move: 1-2");
        BOOST_CHECK_EQUAL(failure_of({"(go think)", "done", "(quit)"}), "the engine makes an illegal move: ");
}

BOOST_AUTO_TEST_CASE(ReportsAnEngineThatEnds)
{
        BOOST_CHECK_EQUAL(failure_of({"(go think)"}), "the engine has ended"); // in its search
        BOOST_CHECK_EQUAL(failure_of({}), "the engine has ended");             // and before it, most of the time
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
