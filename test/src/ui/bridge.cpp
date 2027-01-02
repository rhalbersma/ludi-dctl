//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/transition.hpp> // successor
#include <ludi/dctl/ui/cb.hpp>      // engine, exact_time, games, host, increment_unit_shift, moves, position, read_fen, reset_moves, response, session, to_state, with_time, write_fen
#include <ludi/dctl/ui/dxp.hpp>     // arrival, guest, guest_session, host, session
#include <ludi/dctl/ui/hub.hpp>     // bridge, games, level, line, match, parameter, quoted, reply
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_CASE_TEMPLATE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_REQUIRE, BOOST_REQUIRE_EQUAL
#include <algorithm>                // contains, count_if
#include <chrono>                   // duration, milliseconds
#include <deque>                    // deque
#include <expected>                 // expected, unexpected
#include <format>                   // format
#include <initializer_list>         // initializer_list
#include <optional>                 // nullopt, optional
#include <span>                     // span
#include <string>                   // string
#include <string_view>              // string_view
#include <tuple>                    // tuple
#include <type_traits>              // type_identity
#include <utility>                  // move, pair
#include <variant>                  // variant
#include <vector>                   // vector

namespace {

using namespace ludi::dctl;

using ms = std::chrono::milliseconds;

// The lines of Hub and the events of an engine, in the order in which a bridge is to hear them, and what it says.
template<class Event>
class script
{
public:
        using news = std::variant<std::string, Event>;

private:
        std::deque<news> m_news;

public:
        std::vector<std::string> sent;

        explicit script(std::deque<news> all)
                : m_news(std::move(all))
        {}

        [[nodiscard]] auto receive()
                -> std::optional<news>
        {
                if (m_news.empty()) {
                        return std::nullopt;
                }
                auto next = std::move(m_news.front());
                m_news.pop_front();
                return next;
        }

        // From an engine that answers before anything else is heard.
        void push(news n)
        {
                m_news.push_front(std::move(n));
        }

        void send(std::string_view text)
        {
                sent.emplace_back(text);
        }
};

// An engine that answers when the script has it do so, with the first of its actions, or with none.
struct answer
{
        bool is_right = true;
};

struct engine
{
        using event = answer;

        std::vector<std::string> calls;

        [[nodiscard]] static auto name()
                -> std::string_view
        {
                return "An Engine";
        }

        template<class G>
        [[nodiscard]] static auto plays(std::type_identity<G> /* game */)
                -> bool
        {
                return G::name != hub::games::killer::name;
        }

        [[nodiscard]] static auto parameters()
                -> std::vector<hub::parameter>
        {
                return {{.name = "hash", .value = "64", .type = "int"}};
        }

        [[nodiscard]] auto set(std::string_view name, std::string_view value)
                -> bool
        {
                calls.push_back(std::format("set {} {}", name, value));
                return name == "hash";
        }
};

template<class G, class Engine>
class session
{
        using match_type  = hub::match<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using action_type = match_type::action_type;

        Engine* m_engine;
        std::optional<match_type> m_match;

public:
        static constexpr auto has_slow_start = true;

        explicit session(Engine* e)
                : m_engine(e)
        {}

        void new_game()
        {
                m_engine->calls.emplace_back("new game");
        }

        [[nodiscard]] auto go(match_type const& m, hub::level const& l)
                -> std::expected<void, hub::failure>
        {
                m_match = m;
                m_engine->calls.push_back(std::format("go after {} for {} ms", m.actions.size(), l.move_time.value_or(ms::zero()).count()));
                return {};
        }

        void stop()
        {
                m_engine->calls.emplace_back("stop");
        }

        [[nodiscard]] auto hear(answer const& a) const
                -> std::optional<hub::reply<action_type>>
        {
                if (not a.is_right) {
                        return std::unexpected(hub::failure{.reason = "it is wrong"});
                }
                if (not m_match) {
                        return std::nullopt;
                }
                return successor<G::variant>::actions(m_match->record.state())[0]; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        }
};

using lines = std::vector<std::string>;

constexpr auto start = std::string_view("Wbbbbbbbbbbbbbbbbbbbbeeeeeeeeeewwwwwwwwwwwwwwwwwwww");

struct outcome
{
        lines sent;
        lines calls;
};

[[nodiscard]] auto run(std::deque<script<answer>::news> all)
        -> outcome
{
        auto s = script<answer>(std::move(all));
        auto e = engine();
        hub::bridge<script<answer>, engine, session, hub::games::normal, hub::games::killer>(&s, &e).run();
        return {.sent = s.sent, .calls = e.calls};
}

BOOST_AUTO_TEST_SUITE(HubBridge)

BOOST_AUTO_TEST_CASE(IntroducesTheEngineWithTheGamesThatItPlays)
{
        auto const sent = run({"hub", "quit"}).sent;
        BOOST_CHECK(sent == lines({R"(id name="An Engine")", "param name=variant value=normal type=enum values=normal", "param name=hash value=64 type=int", "wait"}));
}

BOOST_AUTO_TEST_CASE(IsReadyOnceTheEngineHasSearchedForTheFirstTime)
{
        auto const [sent, calls] = run({"set-param name=hash value=8", "set-param name=book value=1", "init", "ping", answer(), "quit"});
        BOOST_CHECK(sent == lines({R"(error message="book is not set to 1")", "pong", "ready"}));
        BOOST_CHECK(calls == lines({"set hash 8", "set book 1", "go after 0 for 0 ms", "new game"}));
}

BOOST_AUTO_TEST_CASE(HasNoVariantThatTheEngineDoesNotPlay)
{
        BOOST_CHECK(run({"set-param name=variant value=killer", "init"}).sent == lines({R"(error message="there is no variant killer")"}));
}

BOOST_AUTO_TEST_CASE(PlaysTheActionOfTheEngine)
{
        auto const [sent, calls] = run({"init", answer(), "new-game", std::format(R"(pos pos={} moves="32-28 19-23")", start), "level move-time=0.25", "go think", answer(), "quit"});
        BOOST_CHECK(sent == lines({"ready", "done move=28x19x23"}));
        BOOST_CHECK(calls == lines({"go after 0 for 0 ms", "new game", "go after 2 for 250 ms", "new game"}));
}

// Nothing but these three can go on while the engine thinks.
BOOST_AUTO_TEST_CASE(AnswersAPingAndStopsAtOnceButPostponesTheRest)
{
        auto const [sent, calls] = run({"init", answer(), std::format("pos pos={}", start), "go think", "new-game", "ping", "stop", answer(), "quit"});
        BOOST_REQUIRE(sent.size() == 3);
        BOOST_CHECK_EQUAL(sent[1], "pong");
        BOOST_CHECK(sent[2].starts_with("done move="));
        BOOST_CHECK(calls == lines({"go after 0 for 0 ms", "go after 0 for 0 ms", "stop", "new game", "new game"}));
}

BOOST_AUTO_TEST_CASE(QuitsWhileTheEngineThinks)
{
        BOOST_CHECK(run({"init", answer(), std::format("pos pos={}", start), "go think", "quit", answer()}).sent == lines({"ready"}));
}

BOOST_AUTO_TEST_CASE(SearchesAfterAPonderHitOnly)
{
        auto const [sent, calls] = run({"init", answer(), std::format("pos pos={}", start), "level move-time=0.25", "go ponder", "ping", "ponder-hit", answer(), "quit"});
        BOOST_CHECK_EQUAL(sent.size(), 3);
        BOOST_CHECK(calls == lines({"go after 0 for 0 ms", "go after 0 for 250 ms", "new game"}));

        // A stop still wants an answer, in as little time as there is.
        auto const stopped = run({"init", answer(), std::format("pos pos={}", start), "go ponder", "stop", answer(), "quit"});
        BOOST_CHECK_EQUAL(stopped.sent.size(), 2);
        BOOST_CHECK(stopped.calls == lines({"go after 0 for 0 ms", "go after 0 for 1 ms", "new game"}));
}

BOOST_AUTO_TEST_CASE(SaysWhatIsWrong)
{
        BOOST_CHECK(run({"go think"}).sent == lines({R"(error message="init comes first")"}));
        BOOST_CHECK(run({"init", answer(), "go think"}).sent == lines({"ready", R"(error message="there is no position to search")"}));
        BOOST_CHECK(run({"init", answer(), std::format("pos pos={} moves=32-26", start)}).sent == lines({"ready", R"(error message="illegal move 32-26")"}));
        BOOST_CHECK(run({"init", answer(), "level time=soon"}).sent == lines({"ready", R"(error message="the level has a number that is not one")"}));
        // The other side waits for an answer all the same.
        BOOST_CHECK(run({"init", answer(), std::format("pos pos={}", start), "go think", answer(false)}).sent == lines({"ready", R"(error message="it is wrong")", "done"}));
        // An answer to nothing is none.
        BOOST_CHECK(run({"init", answer(), answer()}).sent == lines({"ready"}));
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE(CheckerBoardHost)

BOOST_AUTO_TEST_CASE(TheTimeGoesIntoTheArgumentsOfTheApi)
{
        constexpr auto unit = [](unsigned n) -> int { return static_cast<int>(n << cb::increment_unit_shift); };
        constexpr auto pack = [](int left, int increment) -> int { return (left * 0x1'0000) + increment; }; // NOLINT(readability-magic-numbers)

        auto const exact = cb::with_time({}, {.move_time = ms(250)});
        BOOST_CHECK_EQUAL(exact.seconds, 1.0 / 4);
        BOOST_CHECK_EQUAL(exact.info, static_cast<int>(cb::exact_time));

        // In the smallest unit that the time fits in.
        auto const fast = cb::with_time({}, {.time = ms(100), .increment = ms(10)});
        BOOST_CHECK_EQUAL(fast.info, unit(1));
        BOOST_CHECK_EQUAL(fast.more_info, pack(100, 10));
        auto const slow = cb::with_time({}, {.time = ms(300'000), .increment = ms(3'000)});
        BOOST_CHECK_EQUAL(slow.info, unit(2));
        BOOST_CHECK_EQUAL(slow.more_info, pack(30'000, 300));

        // Which is what our own engine reads from them.
        BOOST_CHECK(cb::time_for_move(fast.seconds, fast.info, fast.more_info) == hub::to_limits({.time = ms(100), .increment = ms(10)}).time);

        // The rest only has a share of the time in seconds.
        for (auto const& r : {cb::with_time({}, {.moves = 10, .time = ms(1'000)}), cb::with_time({}, {.time = ms(1'000), .increment = ms(10)}, {.has_increments = false})}) {
                BOOST_CHECK_EQUAL(r.info, 0);
                BOOST_CHECK_EQUAL(r.more_info, 0);
                BOOST_CHECK(r.seconds > 0 and r.seconds < 1);
        }

        // An engine that overruns its share is to take exactly that, or a smaller one where that would be too short.
        constexpr auto enough = ms(2'000);
        auto const share      = cb::with_time({}, {.average = enough}, {.is_exact = true});
        BOOST_CHECK_EQUAL(share.info, static_cast<int>(cb::exact_time));
        BOOST_CHECK_EQUAL(share.seconds, std::chrono::duration<double>(enough).count());
        auto const small = cb::with_time({}, {.time = ms(1'000), .increment = ms(10), .average = ms(500)}, {.is_exact = true});
        BOOST_CHECK_EQUAL(small.info, 0);
        BOOST_CHECK_EQUAL(small.more_info, 0);
        BOOST_CHECK_EQUAL(small.seconds, 1.0 / 10);

        // What the arguments say already stays.
        BOOST_CHECK_EQUAL(cb::with_time({.from = {}, .info = static_cast<int>(cb::reset_moves), .history = {}}, {.time = ms(1)}).info, unit(1) + static_cast<int>(cb::reset_moves));
}

// An action can take two and a half times as much as what is asked for.
BOOST_AUTO_TEST_CASE(AnAverageTimeKeepsABufferOnTheClock)
{
        using std::chrono::microseconds;
        BOOST_CHECK(cb::average_time(ms(60'000), ms(0)) == microseconds(1'996'666));
        BOOST_CHECK(cb::average_time(ms(1'100), ms(100)) == microseconds(116'666));
        BOOST_CHECK(cb::average_time(ms(600), ms(100)) == ms(100));
        BOOST_CHECK(cb::average_time(ms(110), ms(100)) == ms(30));
        BOOST_CHECK(cb::average_time(ms(3), ms(0)) == ms(1));
        for (auto const left : {ms(100), ms(200), ms(500), ms(1'000), ms(10'000)}) {
                for (auto const increment : {ms(0), ms(1), ms(10), ms(100)}) {
                        BOOST_CHECK(5 * cb::average_time(left, increment) / 2 < left);
                }
        }
}

using fen_games = std::tuple<cb::games::checkers, cb::games::italian, cb::games::russian, cb::games::czech>;

BOOST_AUTO_TEST_CASE_TEMPLATE(WritesThePositionsThatItReads, G, fen_games)
{
        for (auto const* const text : {"B:WK18,31:B1,K2", "W:W32:B", "W:W21,22,23,24,25,26,27,28,29,30,31,32:B1,2,3,4,5,6,7,8,9,10,11,12"}) {
                auto const p = cb::read_fen<G>(text);
                BOOST_CHECK_EQUAL(p ? cb::write_fen<G>(*p) : "", text);
        }
}

struct at_once
{
        static void run(auto const& f)
        {
                f();
        }
};

using board_script = script<cb::response>;

template<class Plugin>
[[nodiscard]] auto play(Plugin& p, std::deque<board_script::news> all)
        -> lines
{
        using host = cb::host<Plugin, at_once, board_script>;

        auto s = board_script(std::move(all));
        auto h = host(&p, &s);
        hub::bridge<board_script, host, cb::session, cb::games::checkers, cb::games::suicide>(&s, &h).run();
        return s.sent;
}

BOOST_AUTO_TEST_CASE(PlaysWithOurOwnEngine)
{
        constexpr auto first = std::string_view("Bbbbbbbbbbbbbeeeeeeeewwwwwwwwwwww");

        auto e          = cb::engine<cb::games::checkers>();
        auto const sent = play(e, {"hub", "set-param name=hashsize value=1", "init", std::format("pos pos={}", first), "level move-time=0.01", "go think", std::format("pos pos={} moves=11-15", first), "go think", "quit"});
        BOOST_CHECK(std::ranges::contains(sent, "param name=variant value=checkers type=enum values=\"checkers suicide\""));
        BOOST_CHECK(std::ranges::contains(sent, "param name=hashsize value=64 type=int"));
        BOOST_CHECK(std::ranges::contains(sent, "param name=increments value=true type=bool"));
        BOOST_CHECK(std::ranges::contains(sent, "ready"));
        BOOST_CHECK_EQUAL(std::ranges::count_if(sent, [](std::string const& text) -> bool { return text.starts_with("done move="); }), 2);
        BOOST_CHECK(not std::ranges::contains(sent, "error", [](std::string const& text) -> std::string { return std::string(hub::line(text).command); }));
}

// Makes no move, and keeps what it is called with.
struct idle_plugin
{
        std::vector<std::string> commands;
        std::vector<int> infos;

        [[nodiscard]] auto get_move(cb::board& /* squares */, int /* to_move */, double /* seconds */, std::span<char> /* status */, int& /* play_now */, int info, int /* more_info */, cb::move& /* m */)
                -> cb::result
        {
                infos.push_back(info);
                return cb::result::unknown;
        }

        [[nodiscard]] auto command(std::string_view text, std::span<char> /* reply */)
                -> bool
        {
                commands.emplace_back(text);
                return text.starts_with("set");
        }
};

// Leaves the board as it is, and only tells its move, which is the first that there is.
struct telling_plugin
{
        std::vector<int> infos;

        [[nodiscard]] auto get_move(cb::board& squares, int to_move, double /* seconds */, std::span<char> /* status */, int& /* play_now */, int info, int /* more_info */, cb::move& m)
                -> cb::result
        {
                infos.push_back(info);
                if (auto const s = cb::to_state<cb::games::checkers>({.squares = squares, .to_move = to_move}); s) {
                        m = cb::moves<cb::games::checkers>(*s).front();
                }
                return cb::result::unknown;
        }

        [[nodiscard]] static auto command(std::string_view /* text */, std::span<char> /* reply */)
                -> bool
        {
                return false;
        }
};

// Is told to play while it still prepares its first search, and moves in the second.
struct slow_plugin
{
        std::vector<double> times;

        [[nodiscard]] auto get_move(cb::board& squares, int /* to_move */, double seconds, std::span<char> /* status */, int& play_now, int /* info */, int /* more_info */, cb::move& /* m */)
                -> cb::result
        {
                times.push_back(seconds);
                if (times.size() == 1) {
                        play_now = 1;
                } else if (play_now == 0) {
                        squares = cb::board();
                }
                return cb::result::unknown;
        }

        [[nodiscard]] static auto command(std::string_view /* text */, std::span<char> /* reply */)
                -> bool
        {
                return false;
        }
};

BOOST_AUTO_TEST_CASE(AnEngineThatWasStoppedBeforeItHadAMoveSearchesAgain)
{
        constexpr auto asked    = 5.0;
        constexpr auto at_least = 0.001;

        auto p = slow_plugin();
        auto s = board_script({});
        auto h = cb::host<slow_plugin, at_once, board_script>(&p, &s);
        h.start({.from = {.squares = {{{1}}}, .to_move = 0}, .seconds = asked, .info = 0, .more_info = 0, .history = {}});
        BOOST_CHECK(p.times == std::vector({asked, at_least}));
}

BOOST_AUTO_TEST_CASE(PlaysTheMoveOfAnEngineThatLeavesTheBoardAsItIs)
{
        auto p          = telling_plugin();
        auto const sent = play(p, {"set-param name=exact value=true", "set-param name=exact value=maybe", "set-param name=exact value=true", "init", "pos pos=Bbbbbbbbbbbbbeeeeeeeewwwwwwwwwwww", "level time=1", "go think", "quit"});
        BOOST_CHECK(std::ranges::contains(sent, R"(error message="exact is not set to maybe")"));
        BOOST_CHECK(std::ranges::any_of(sent, [](std::string const& text) -> bool { return text.starts_with("done move="); }));
        BOOST_CHECK(p.infos == std::vector({static_cast<int>(cb::reset_moves), 0}));
}

BOOST_AUTO_TEST_CASE(TheUserCanNameTheGameOfAnEngine)
{
        auto p           = slow_plugin();
        auto s           = board_script({});
        using host       = cb::host<slow_plugin, at_once, board_script>;
        auto const plain = host(&p, &s);
        auto const named = host(&p, &s, "russian-giveaway");

        // It doesn't say what it plays, which is then checkers.
        BOOST_CHECK(plain.plays(std::type_identity<cb::games::checkers>()));
        BOOST_CHECK(not plain.plays(std::type_identity<cb::games::russian_giveaway>()));
        BOOST_CHECK(named.plays(std::type_identity<cb::games::russian_giveaway>()));
        BOOST_CHECK(not named.plays(std::type_identity<cb::games::checkers>()));
}

BOOST_AUTO_TEST_CASE(TheTimeForAnActionCanComeFromTheProgram)
{
        auto const r = cb::with_time({}, {.time = ms(1'000), .increment = ms(10), .average = ms(20)});
        BOOST_CHECK_EQUAL(r.seconds, 1.0 / 50);

        auto const no_clock = cb::with_time({}, {.average = ms(20)});
        BOOST_CHECK_EQUAL(no_clock.seconds, 1.0 / 50);
        BOOST_CHECK_EQUAL(no_clock.info, 0);
        BOOST_CHECK_EQUAL(no_clock.more_info, 0);
}

BOOST_AUTO_TEST_CASE(TellsTheGameSinceTheLastCaptureOrPawnMove)
{
        auto p          = idle_plugin();
        auto const sent = play(p, {"set-param name=increments value=false", "init", R"(pos pos=BeeeeBeeeeeeeeeeeeeeeeeeeeeeeeWew moves="5-9 30-26 9-14")", "level time=1 inc=0.1", "go think", "go think", "quit"});
        BOOST_CHECK(std::ranges::contains(p.commands, "set gamehist B:WK30,32:BK5 5-9 30-26 9-14"));
        BOOST_CHECK(std::ranges::contains(sent, "done"));
        // Without increments, and with a new game only once. Each search without a move has another after it.
        BOOST_CHECK(p.infos == std::vector({static_cast<int>(cb::reset_moves), 0, 0, 0, 0, 0}));

        auto after = idle_plugin();
        static_cast<void>(play(after, {"init", R"(pos pos=BeeeeBeeeeeeeeeeeeeeeeeeeeeeeeWew moves="5-9 32-27 9-14")", "go think", "quit"}));
        BOOST_REQUIRE(not after.commands.empty());
        BOOST_CHECK_EQUAL(after.commands.back(), "set gamehist B:W27,K30:BK9 9-14");
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE(DamExchangeHost)

struct wire
{
        lines sent;
        bool is_open = true;

        [[nodiscard]] auto is_closed() const
                -> bool
        {
                return not is_open;
        }

        void send(std::string_view text)
        {
                sent.emplace_back(text);
        }
};

using wire_script = script<dxp::arrival>;

[[nodiscard]] auto hears(std::string text)
        -> dxp::arrival
{
        return {.text = std::move(text)};
}

[[nodiscard]] auto play(std::deque<wire_script::news> all, bool is_open = true)
        -> std::pair<lines, lines>
{
        using host = dxp::host<wire>;

        auto w = wire{.sent = {}, .is_open = is_open};
        auto s = wire_script(std::move(all));
        auto h = host(&w, "Dam 2.2");
        hub::bridge<wire_script, host, dxp::session, hub::games::normal>(&s, &h).run();
        return {s.sent, w.sent};
}

[[nodiscard]] auto accepts()
        -> dxp::arrival
{
        return hears(std::format("A{:<32}0", "Follower"));
}

BOOST_AUTO_TEST_CASE(AsksForAGameAndThenTellsTheMovesOnly)
{
        auto const [sent, wired] = play({"set-param name=minutes value=5", "init", std::format("pos pos={}", start), "level time=60", "go think", accepts(), hears("M0001322800"), std::format(R"(pos pos={} moves="32-28 19-23")", start), "go think", hears("M000128190123"), "quit"});
        BOOST_CHECK(sent == lines({"ready", "done move=32-28", "done move=28x19x23"}));
        BOOST_REQUIRE(wired.size() == 3);
        BOOST_CHECK_EQUAL(wired[0], std::format("R01{:<32}W005075BWzzzzzzzzzzzzzzzzzzzzeeeeeeeeeewwwwwwwwwwwwwwwwwwww", "Ludi"));
        BOOST_CHECK(wired[1].starts_with('M') and wired[1].ends_with("192300"));
        // So that it does not wait for the rest of the game.
        BOOST_CHECK_EQUAL(wired[2], "E00");
}

BOOST_AUTO_TEST_CASE(HasAnotherGameWhereThePositionIsNotTheNext)
{
        auto const [sent, wired] = play({"init", std::format("pos pos={}", start), "go think", accepts(), hears("M0001322800"), std::format(R"(pos pos={} moves="31-27 19-23")", start), "go think", hears("E00"), accepts(), "quit"});
        BOOST_CHECK(sent == lines({"ready", "done move=32-28"}));
        BOOST_REQUIRE(wired.size() == 4);
        BOOST_CHECK(wired[0].starts_with("R01"));
        BOOST_CHECK_EQUAL(wired[1], "E00");
        BOOST_CHECK(wired[2].starts_with("R01"));
}

BOOST_AUTO_TEST_CASE(HasTheSettingsOfAGameAsParameters)
{
        auto const [sent, wired] = play({"hub", "set-param name=minutes value=5000", "set-param name=moves value=40", "set-param name=moves value=-1", "set-param name=moves value=many", "set-param name=book value=1", "init", std::format("pos pos={}", start), "go think", "quit"});
        BOOST_CHECK(sent == lines({
                                    R"(id name="Dam 2.2")",
                                    "param name=variant value=normal type=enum values=normal",
                                    "param name=minutes value=0 type=int",
                                    "param name=moves value=75 type=int",
                                    "wait",
                                    R"(error message="moves is not set to -1")",
                                    R"(error message="moves is not set to many")",
                                    R"(error message="book is not set to 1")",
                                    "ready",
                            }));
        BOOST_REQUIRE(wired.size() == 1);
        BOOST_CHECK(wired[0].starts_with(std::format("R01{:<32}W999040B", "Ludi")));
}

// Which it only asks for once the follower has confirmed that the last one is over.
BOOST_AUTO_TEST_CASE(HasANewGameWhenToldSo)
{
        auto const position      = std::format("pos pos={}", start);
        auto const [sent, wired] = play({"init", "new-game", position, "go think", accepts(), hears("M0001322800"), "new-game", position, "go think", hears("E00"), accepts(), hears("M0001322700"), "quit"});
        BOOST_CHECK(sent == lines({"ready", "done move=32-28", "done move=32-27"}));
        BOOST_REQUIRE(wired.size() == 4);
        BOOST_CHECK(wired[0].starts_with("R01"));
        BOOST_CHECK_EQUAL(wired[1], "E00");
        BOOST_CHECK_EQUAL(wired[2], wired[0]);
}

// There is no way to have a move at once, nor is there a use for what comes when nothing was asked.
BOOST_AUTO_TEST_CASE(HasNoUseForWhatComesOutOfTurn)
{
        auto const [sent, wired] = play({"init", accepts(), hears("M0001322800"), hears("E00"), hears(std::format("R01{:<32}W005000A", "Other")), std::format("pos pos={}", start), "go think", hears("M0001322800"), "stop", accepts(), hears("M0001322800"), "quit"});
        BOOST_CHECK(sent == lines({"ready", "done move=32-28"}));
        BOOST_REQUIRE(wired.size() == 4);
        BOOST_CHECK_EQUAL(wired[0], "E00");
        BOOST_CHECK_EQUAL(wired[1], std::format("A{:<32}3", "Ludi"));
        BOOST_CHECK(wired[2].starts_with("R01"));
}

[[nodiscard]] auto refuses()
        -> dxp::arrival
{
        return hears(std::format("A{:<32}2", "Follower"));
}

// As it does after the program that it played with has gone. It may or may not confirm that the last game is over.
BOOST_AUTO_TEST_CASE(EndsAGameThatTheOtherProgramIsStillIn)
{
        auto const position = std::format("pos pos={}", start);
        for (auto const& answers : {std::deque<wire_script::news>{refuses(), hears("E00"), accepts()}, std::deque<wire_script::news>{refuses(), accepts()}}) {
                auto all = std::deque<wire_script::news>({"init", position, "go think"});
                all.insert(all.end(), answers.begin(), answers.end());
                all.insert(all.end(), {hears("M0001322800"), "quit"});
                auto const [sent, wired] = play(all);
                BOOST_CHECK(sent == lines({"ready", "done move=32-28"}));
                BOOST_REQUIRE(wired.size() == 4);
                BOOST_CHECK_EQUAL(wired[1], "E00");
                BOOST_CHECK_EQUAL(wired[2], wired[0]);
                BOOST_CHECK_EQUAL(wired[3], "E00");
        }
}

BOOST_AUTO_TEST_CASE(SaysWhatTheOtherProgramDoesWrong)
{
        auto const go = [](std::deque<wire_script::news> const& answers) -> std::pair<lines, lines> {
                auto all = std::deque<wire_script::news>({"init", std::format("pos pos={}", start), "go think"});
                all.insert(all.end(), answers.begin(), answers.end());
                return play(all);
        };
        BOOST_CHECK(go({refuses(), refuses()}).first == lines({"ready", R"(error message="the other program does not accept the game")", "done"}));
        BOOST_CHECK(go({accepts(), hears("M0001322600")}).first == lines({"ready", R"(error message="illegal move M0001322600")", "done"}));
        BOOST_CHECK(go({dxp::arrival()}).first == lines({"ready", R"(error message="the connection is closed")", "done"}));

        // Nor is there an answer to come once the connection is closed.
        BOOST_CHECK(play({dxp::arrival(), "init", std::format("pos pos={}", start), "go think"}, false).first == lines({"ready", R"(error message="the connection is closed")", "done"}));

        // It may give up a game once, and then has to go on.
        auto const [sent, wired] = go({accepts(), hears("E10"), accepts(), hears("E10")});
        BOOST_CHECK(sent == lines({"ready", R"(error message="the other program gives up")", "done claim=resign"}));
        BOOST_CHECK_EQUAL(wired.size(), 4);

        // What it may not ask, and what is no message.
        auto const [none, declined] = go({accepts(), hears("B001W"), hears("nonsense"), hears("Chello")});
        BOOST_CHECK(none == lines({"ready"}));
        BOOST_REQUIRE(declined.size() == 3);
        BOOST_CHECK_EQUAL(declined[1], "K2");
}

BOOST_AUTO_TEST_SUITE_END()

// The same, with a program that asks for the games itself.
BOOST_AUTO_TEST_SUITE(DamExchangeGuest)

using DamExchangeHost::hears;
using DamExchangeHost::wire;
using DamExchangeHost::wire_script;

[[nodiscard]] auto play(std::deque<wire_script::news> all, bool is_open = true)
        -> std::pair<lines, lines>
{
        using guest = dxp::guest<wire>;

        auto w = wire{.sent = {}, .is_open = is_open};
        auto s = wire_script(std::move(all));
        auto g = guest(&w);
        hub::bridge<wire_script, guest, dxp::guest_session, hub::games::normal>(&s, &g).run();
        return {s.sent, w.sent};
}

// The color is that of the follower, and so of this side.
[[nodiscard]] auto asks(std::string_view rest)
        -> dxp::arrival
{
        return hears(std::format("R01{:<32}{}", "KingsRow", rest));
}

[[nodiscard]] auto answer(char acceptance)
        -> std::string
{
        return std::format("A{:<32}{}", "Ludi", acceptance);
}

[[nodiscard]] auto complaint(std::string_view reason, std::string_view claim = "")
        -> lines
{
        return {"ready", std::format("error message={}", hub::quoted(reason)), std::format("done{}", claim)};
}

BOOST_AUTO_TEST_CASE(PlaysTheGameThatTheOtherProgramAsksFor)
{
        auto const [sent, wired] = play({asks("Z001075A"), "init", std::format("pos pos={}", start), "go think", hears("M0001322800"), hears("B001W"), std::format(R"(pos pos={} moves="32-28 19-23")", start), "go think", hears("M000128190123"), "new-game", hears("E00"), asks("W001075A"), std::format("pos pos={} moves=32-28", start), "go think", hears("M0001192300"), "quit"});
        BOOST_CHECK(sent == lines({"ready", "done move=32-28", "done move=28x19x23", "done move=19-23"}));
        BOOST_REQUIRE_EQUAL(wired.size(), 7);
        BOOST_CHECK_EQUAL(wired[0], answer('0'));
        BOOST_CHECK_EQUAL(wired[1], "K2");
        BOOST_CHECK(wired[2].starts_with('M') and wired[2].ends_with("192300"));
        BOOST_CHECK_EQUAL(wired[3], "E00");
        // White has made the first move before the other program hears of it.
        BOOST_CHECK_EQUAL(wired[4], answer('0'));
        BOOST_CHECK(wired[5].starts_with('M') and wired[5].ends_with("322800"));
        BOOST_CHECK_EQUAL(wired[6], "E00");
}

BOOST_AUTO_TEST_CASE(WaitsForAGame)
{
        auto const [sent, wired] = play({"hub", "set-param name=moves value=40", "init", std::format("pos pos={}", start), "go think", hears("Chello"), hears("M0001322800"), hears("E00"), asks("Z001075BWzzzzzzzzzzzzzzzzzzzzeeeeeeeeeewwwwwwwwwwwwwwwwwwww"), hears("M0001322800"), hears("M0001322800"), "quit"});
        BOOST_CHECK(sent == lines({R"(id name="DamExchange engine")", "param name=variant value=normal type=enum values=normal", "wait", R"(error message="moves is not set to 40")", "ready", "done move=32-28"}));
        BOOST_CHECK(wired == lines({answer('0'), "E00"}));
}

BOOST_AUTO_TEST_CASE(RefusesAnotherGame)
{
        auto const position = std::format("pos pos={}", start);
        auto const refused  = lines{answer('2')};

        // Before it is to move, and after that.
        for (auto const& [asked, reason] : {
                     std::pair("W001075A", "the other program asks for a game with black"),
                     std::pair("Z001075BWzzzzzzzzzzzzzzzzzzzeeeeeeeeeeewwwwwwwwwwwwwwwwwwww", "the other program asks for a game from another position: W:B1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19:W31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50"),
                     std::pair("Z001075BWzz", "the other program asks for a game from a position that is not one"),
             }) {
                auto const before = play({asks(asked), "init", position, "go think", "quit"});
                BOOST_CHECK(before.first == complaint(reason));
                BOOST_CHECK(before.second == refused);
                auto const after = play({"init", position, "go think", asks(asked), "quit"});
                BOOST_CHECK(after.first == complaint(reason));
                BOOST_CHECK(after.second == refused);
        }
        BOOST_CHECK(play({"init", std::format("pos pos={} moves=32-28", start), "go think", asks("Z001075A"), "quit"}).first == complaint("the other program asks for a game with white"));
}

BOOST_AUTO_TEST_CASE(HasAnotherGameToWaitForWhereThePositionIsNotTheNext)
{
        auto const [sent, wired] = play({asks("Z001075A"), "init", std::format("pos pos={}", start), "go think", hears("M0001322800"), std::format(R"(pos pos={} moves="31-27 19-23")", start), "go think", "quit"});
        BOOST_CHECK(sent == lines({"ready", "done move=32-28"}));
        BOOST_CHECK(wired == lines({answer('0'), "E00"}));
}

BOOST_AUTO_TEST_CASE(ReportsAProgramThatLeavesOrCheats)
{
        auto const first = std::deque<wire_script::news>{asks("Z001075A"), "init", std::format("pos pos={}", start), "go think"};
        auto const with  = [&](std::initializer_list<wire_script::news> more) -> std::pair<lines, lines> {
                auto all = first;
                all.append_range(more);
                return play(std::move(all));
        };
        BOOST_CHECK(with({hears("M0001322700"), hears("M0001322700"), "quit"}).first == lines({"ready", "done move=32-27"}));
        BOOST_CHECK(with({hears("M0001322200"), "quit"}).first == complaint("illegal move M0001322200"));
        for (auto const& [end, reason, claim] : {
                     std::tuple("E00", "the other program ends the game", ""),
                     std::tuple("E10", "the other program gives up", " claim=resign"),
                     std::tuple("E20", "the other program ends the game as a draw", " claim=draw"),
                     std::tuple("E30", "the other program ends the game as won", " claim=win"),
             }) {
                BOOST_CHECK(with({hears(end), "quit"}) == std::pair(complaint(reason, claim), lines({answer('0'), "E00"})));
        }
        BOOST_CHECK(with({dxp::arrival(), "quit"}).first == complaint("the connection is closed"));

        // While the other side thinks, it only turns out later.
        auto const later = with({hears("M0001322800"), hears("E20"), std::format(R"(pos pos={} moves="32-28 19-23")", start), "go think", "quit"});
        BOOST_CHECK(later.first == lines({"ready", "done move=32-28", R"(error message="the other program ends the game as a draw")", "done claim=draw"}));
        BOOST_CHECK(play({"init", std::format("pos pos={}", start), "go think"}, false).first == complaint("the connection is closed"));
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
