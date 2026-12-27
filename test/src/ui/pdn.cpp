//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/state.hpp>      // initial_state
#include <ludi/dctl/transition.hpp> // basic_successor
#include <ludi/dctl/ui/pdn.hpp>     // comment, change, game, game_type, glyph, line, ply, read, read_action, read_games, read_line, result, to_game, turn, variation, write, write_action
#include <ludi/dctl/variant.hpp>    // variants
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_CASE_TEMPLATE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_CHECK_EXCEPTION, BOOST_CHECK_THROW, BOOST_REQUIRE, BOOST_REQUIRE_EQUAL, BOOST_TEST_CONTEXT
#include <format>                   // format, format_error, make_format_args, vformat
#include <optional>                 // nullopt
#include <random>                   // mt19937
#include <ranges>                   // iota
#include <set>                      // set
#include <stdexcept>                // invalid_argument, logic_error
#include <string>                   // string
#include <string_view>              // string_view
#include <tuple>                    // tuple

namespace {

using namespace ludi::dctl;

template<variant const& V>
struct variant_c
{
        static constexpr auto const& value = V; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
};

using all_variants = std::tuple<
        variant_c<variants::international>, variant_c<variants::brazilian>, variant_c<variants::canadian>, variant_c<variants::sri_lankan>,
        variant_c<variants::killer>, variant_c<variants::giveaway>, variant_c<variants::breakthrough>, variant_c<variants::frisian>, variant_c<variants::frysk>,
        variant_c<variants::checkers>, variant_c<variants::suicide>, variant_c<variants::kingscourt>, variant_c<variants::czech>, variant_c<variants::italian>,
        variant_c<variants::pool>, variant_c<variants::russian>, variant_c<variants::spanish>, variant_c<variants::thai>>;

// What the actions of a position are written as.
template<variant const& V>
[[nodiscard]] auto written(std::string_view fen)
        -> std::set<std::string>
{
        auto const s = pdn::read<V>()(fen); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        auto result  = std::set<std::string>();
        for (auto const& a : basic_successor<V>::actions(s)) { // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                result.insert(pdn::write_action<V>(s, a));     // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        }
        return result;
}

BOOST_AUTO_TEST_SUITE(PortableDraughtsNotation)

BOOST_AUTO_TEST_CASE(ReadsTheItemsOfAGame)
{
        auto const games = pdn::read_games(
                "% Board game: International Draughts 10x10\n"
                "[White \"a \\\"quote\\\"\"]\n"
                "[Event \"\"]\n"
                R"(1.32-28!? { why } 19-23(?) $2 ( 1... 18-23 2. 38-32 (2. 37-32) ) 2. 28x19 14x23 /FEN "W:W32:B1"/ 3. ... 01 - 07 *)"
        );
        auto const expected = pdn::game{
                .tags  = {{.name = "White", .value = R"(a "quote")"}, {.name = "Event", .value = ""}},
                .items = {
                        {pdn::ply{.turn = pdn::turn{.number = 1}, .action = "32-28", .strength = "!?"}},
                        {pdn::comment{" why "}},
                        {pdn::ply{.action = "19-23", .strength = "(?)"}},
                        {pdn::glyph{2}},
                        {pdn::variation{{
                                {pdn::ply{.turn = pdn::turn{.number = 1, .is_second = true}, .action = "18-23"}},
                                {pdn::ply{.turn = pdn::turn{.number = 2}, .action = "38-32"}},
                                {pdn::variation{{{pdn::ply{.turn = pdn::turn{.number = 2}, .action = "37-32"}}}}},
                        }}},
                        {pdn::ply{.turn = pdn::turn{.number = 2}, .action = "28x19"}},
                        {pdn::ply{.action = "14x23"}},
                        {pdn::change{R"(FEN "W:W32:B1")"}},
                        {pdn::ply{.turn = pdn::turn{.number = 3, .is_second = true}, .action = "1-7"}},
                },
                .result = "*"
        };
        BOOST_REQUIRE_EQUAL(games.size(), 1UZ);
        BOOST_CHECK(games.front() == expected);
        BOOST_CHECK(games.front().find("White") == R"(a "quote")");
        BOOST_CHECK(games.front().find("Black") == std::nullopt);
}

BOOST_AUTO_TEST_CASE(WritesAResultForBayesElo)
{
        auto const written_result = [](std::string const& tags, std::string const& end) -> std::string {
                return std::format("{:bayeselo}", pdn::read_games(R"([Event "x"][White "A \"1\""][Black "B"])" + tags + " 1. 32-28 " + end).front());
        };
        auto const expected = [](std::string const& r) -> std::string {
                return R"([White "A \"1\""])"
                       "\n"
                       R"([Black "B"])"
                       "\n"
                       R"([Result ")" +
                       r + "\"]\n\n" + r + "\n\n";
        };
        for (auto const& [tags, end, result] : {
                     std::tuple(R"([Result "2-0"])", "*", "1-0"),
                     std::tuple(R"([Result "0-2"])", "*", "0-1"),
                     std::tuple(R"([Result "1-1"])", "*", "1/2-1/2"),
                     std::tuple(R"([Result "1-0"])", "*", "1-0"),
                     std::tuple(R"([Result "0-1"])", "*", "0-1"),
                     std::tuple(R"([Result "1/2-1/2"])", "*", "1/2-1/2"),
                     // The result at the end is for a game without one in its tag.
                     std::tuple("", "0-2", "0-1"),
                     std::tuple(R"([Result "*"])", "2-0", "1-0"),
                     std::tuple(R"([Result "1-1"])", "2-0", "1/2-1/2"),
                     std::tuple(R"([Result "0-0"])", "2-0", "*"),
                     std::tuple(R"([Result "*"])", "*", "*"),
                     std::tuple(R"([Result "1+ - 1-"])", "*", "*"),
             }) {
                BOOST_TEST_CONTEXT(tags << ' ' << end)
                {
                        BOOST_CHECK_EQUAL(written_result(tags, end), expected(result));
                }
        }
        // One without two names has no result either.
        for (auto const* const names : {R"([White "A"])", R"([Black "B"])", R"([White "A"][Black "?"])", R"([White ""][Black "B"])"}) {
                BOOST_CHECK(std::format("{:bayeselo}", pdn::read_games(names + std::string(R"([Result "2-0"] *)")).front()).ends_with("[Result \"*\"]\n\n*\n\n"));
        }
        auto const g = pdn::game();
        BOOST_CHECK_THROW(static_cast<void>(std::vformat("{:p}", std::make_format_args(g))), std::format_error);
        BOOST_CHECK_THROW(static_cast<void>(std::vformat("{:pdn }", std::make_format_args(g))), std::format_error);
}

BOOST_AUTO_TEST_CASE(EndsAGameWithAnyResult) // NOLINT(readability-function-cognitive-complexity): the macros of the checks
{
        for (auto const* const r : {"1-0", "0-1", "1/2-1/2", "2-0", "1-1", "0-2", "0-0", "*"}) {
                BOOST_TEST_CONTEXT(r)
                {
                        // An action may begin as a result does.
                        auto const games = pdn::read_games("1. 1-10 1-18 " + std::string(r) + "\n[Round \"2\"] " + r);
                        BOOST_REQUIRE_EQUAL(games.size(), 2UZ);
                        BOOST_CHECK_EQUAL(games.front().items.size(), 2UZ);
                        BOOST_CHECK_EQUAL(games.front().result, r);
                        BOOST_CHECK_EQUAL(games.back().result, r);
                        BOOST_CHECK(games.back().items.empty());
                }
        }
        BOOST_CHECK(pdn::read_games("").empty());
        BOOST_CHECK(pdn::read_games(" \n% nothing\n").empty());
        BOOST_CHECK(pdn::read_games("32-28").front().result.empty());
        BOOST_CHECK_EQUAL(pdn::read_games("1. 32-28 77. ... *").front().items.size(), 1UZ);
}

BOOST_AUTO_TEST_CASE(RefusesWhatIsNoGame) // NOLINT(readability-function-cognitive-complexity): the macros of the checks
{
        for (auto const* const text : {
                     "1. 33-29 { nested { comment } }", "1. 1-0", "1. - -", "1. 2. 32-28", "*", "32-28 * *", R"([Event "a")", "[Event a]", R"([event "a"])", R"([Event "a])",
                     R"([Event "a"] 32-28 [Event "b"] 32-28)", "{ open", "( 32-28", "( )", "/FEN", "32", "32-", "32-28-23", "32-28x23", "3228 1823", "32-280", "$", "99999999999. 32-28", "32-28 )", "32-28 hello"
             }) {
                BOOST_TEST_CONTEXT(text)
                {
                        BOOST_CHECK_THROW(static_cast<void>(pdn::read_games(text)), std::invalid_argument);
                }
        }
        BOOST_CHECK_THROW(static_cast<void>(pdn::read_games(std::string(100'000, '('))), std::invalid_argument);
        BOOST_CHECK_EXCEPTION(static_cast<void>(pdn::read_games("1. 32-28\n\n2. 1-0")), std::invalid_argument, [](auto const& e) -> bool { return std::string_view(e.what()).starts_with("line 3: "); });
}

BOOST_AUTO_TEST_CASE(WritesWhatItReads)
{
        auto const* const text =
                "[White \"a \\\"quote\\\"\"]\n"
                "[Result \"2-0\"]\n"
                "1. 32-28!? { why } 19-23(?) $2 (1... 18-23 2. 38-32 (2. 37-32)) 2. 28x19 14x23\n"
                "/FEN \"W:W32:B1\"/ 3... 1-7 *\n\n";
        BOOST_CHECK_EQUAL(std::format("{}", pdn::read_games(text).front()), text);

        // The standard has no way to write these.
        BOOST_CHECK_THROW(static_cast<void>(std::format("{}", pdn::game{.items = {{pdn::comment{"}"}}}})), std::format_error);
        BOOST_CHECK_THROW(static_cast<void>(std::format("{}", pdn::game{.items = {{pdn::change{"/"}}}})), std::format_error);
        BOOST_CHECK_THROW(static_cast<void>(std::format("{}", pdn::game{.tags = {{.name = "Site", .value = "C:\\"}}})), std::format_error);
}

BOOST_AUTO_TEST_CASE(WritesAnAmbiguousCaptureInFull)
{
        // The example of the standard, with 47x36 along either 14 or 19 and 20.
        auto const* const fen = "B:BK47:W14,19,29,31,42";
        BOOST_CHECK(written<variants::international>(fen) == (std::set<std::string>{"47x38x24x13x36", "47x38x20x9x36"}));

        auto const s    = pdn::read<variants::international>()(fen);
        auto const read = [&](std::string_view text) -> auto { return pdn::read_action<variants::international>(s, text); };
        BOOST_CHECK(not read("47x36"));
        BOOST_REQUIRE(read("47x38x24x13x36"));
        BOOST_REQUIRE(read("47x38x20x9x36"));
        BOOST_CHECK(read("47x38x24x13x36") != read("47x38x20x9x36"));
        BOOST_CHECK(read("47x9x36") == read("47x38x20x9x36")); // enough to tell it from the other
        BOOST_CHECK(not read("47x13x36"));                     // on either way
        BOOST_CHECK(not read("47x13x24x36"));                  // in another order
        BOOST_CHECK(not read("47x33x36x36"));

        // From games that were played.
        BOOST_CHECK(written<variants::checkers>("B:B6,7,8,10,12,13:W14,15,18,21,22,23,30") == (std::set<std::string>{"10x17x26", "10x19x26"}));
        BOOST_CHECK(written<variants::checkers>("W:B1,2,4,6,8,10,11,13,18,19,27:W15,21,25,26,28,30,31,32") == (std::set<std::string>{"31x24", "32x23x16x7", "32x23x14x7"}));
        BOOST_CHECK(written<variants::italian>("B:B9,7,1,2,3,4:W30,31,25,21,22,18,13,14,6") == (std::set<std::string>{"3x10x17x26", "3x10x19x26"}));
}

BOOST_AUTO_TEST_CASE(ReadsAnActionInEitherNotation)
{
        auto const s = initial_state<variants::russian>();
        auto const a = pdn::read_action<variants::russian>(s, "c3-d4");
        BOOST_REQUIRE(a);
        BOOST_CHECK_EQUAL(pdn::write_action<variants::russian>(s, a.value()), "c3-d4"); // NOLINT(bugprone-unchecked-optional-access): BOOST_REQUIRE has checked it
        for (auto const* const text : {"c3d4", "c3 - d4", "22-18"}) {
                BOOST_CHECK(pdn::read_action<variants::russian>(s, text) == a);
        }
        for (auto const* const text : {"", "c3", "c3-c4", "c3-e5", "z9-d4", "0-18", "22-99", "22-"}) {
                BOOST_CHECK(not pdn::read_action<variants::russian>(s, text));
        }
        BOOST_CHECK(written<variants::russian>("W:Wc3:Bd4") == (std::set<std::string>{"c3:e5"}));
        BOOST_CHECK(written<variants::brazilian>("W:Wc3:Bd4") == (std::set<std::string>{"c3xe5"}));
        BOOST_CHECK(written<variants::czech>("W:Wc3:Bd4") == (std::set<std::string>{"c3xe5"}));
}

BOOST_AUTO_TEST_CASE(PlaysALine) // NOLINT(readability-function-cognitive-complexity): the macros of the checks
{
        auto const g = pdn::read_games("1. 32-28 19-23 (1... 18-23 2. 38-32) 2. 28x19 14x23 3. 50-1 1-7 *").front();
        auto const l = pdn::read_line<variants::international>(g);
        BOOST_CHECK(l.start == initial_state<variants::international>());
        BOOST_CHECK_EQUAL(l.actions.size(), 4UZ);
        BOOST_CHECK_EQUAL(l.rest, "50-1");

        auto const c = pdn::read_line<variants::international>(pdn::read_games(R"(32-28 /FEN "W:W50:B1"/ 50-44)").front());
        BOOST_CHECK_EQUAL(c.actions.size(), 1UZ);
        BOOST_CHECK_EQUAL(c.rest, R"(FEN "W:W50:B1")");

        for (auto const* const fen : {"W:W32:B32", "W:W1:B2", "W:W32:B50", "W:W60:B1", "hello"}) {
                BOOST_TEST_CONTEXT(fen)
                {
                        auto const h = pdn::game{.tags = {{.name = "FEN", .value = fen}}};
                        BOOST_CHECK_THROW(static_cast<void>(pdn::read_line<variants::international>(h)), std::logic_error);
                }
        }
}

BOOST_AUTO_TEST_CASE(NumbersTheActionsFromTheSideThatBegins)
{
        auto const text = [](auto const& l) -> std::string { return std::format("{:pdn}", pdn::to_game(l)); };
        BOOST_CHECK_EQUAL(
                text(pdn::read_line<variants::international>(pdn::read_games(R"([FEN "B:W28:B1,2"] 1-6 28-23 6-11)").front())),
                "[GameType \"20,W,10,10,N2,0\"]\n[FEN \"B:B1,2:W28\"]\n1... 1-6 2. 28-23 6-11 *\n\n"
        );
        BOOST_CHECK_EQUAL(
                text(pdn::read_line<variants::checkers>(pdn::read_games("9-14 22-17 11-15").front())),
                "[GameType \"21,B,8,8,N1,0\"]\n1. 9-14 22-17 2. 11-15 *\n\n"
        );
}

BOOST_AUTO_TEST_CASE(NumbersTheSpanishBoardFromTheSideOfWhite)
{
        // https://www.fmjd.org/sections/pt/Portuguese%20-%20Spanish%20Draughts_Rules_2026_EN%20.pdf (2.2, A.3 no. 81)
        auto const start = std::string_view("W:W1,2,3,4,5,6,7,8,9,10,11,12:B21,22,23,24,25,26,27,28,29,30,31,32");
        BOOST_CHECK(pdn::read<variants::spanish>()(start) == initial_state<variants::spanish>());
        BOOST_CHECK(written<variants::spanish>(start) == (std::set<std::string>{"9-13", "10-13", "10-14", "11-14", "11-15", "12-15", "12-16"}));
        BOOST_CHECK(written<variants::spanish>("W:W1,2,3,4,5,6,7,8,9,11,12,14:B18,22,23,24,25,26,27,28,29,30,31,32") == (std::set<std::string>{"14x21"}));
}

BOOST_AUTO_TEST_CASE(HasTheGameTypesOfTheStandard)
{
        BOOST_CHECK(pdn::game_type(variants::international) == "20,W,10,10,N2,0");
        BOOST_CHECK(pdn::game_type(variants::checkers) == "21,B,8,8,N1,0");
        BOOST_CHECK(pdn::game_type(variants::italian) == "22,W,8,8,N2,1");
        BOOST_CHECK(pdn::game_type(variants::pool) == "23,B,8,8,N1,0");
        BOOST_CHECK(pdn::game_type(variants::russian) == "25,W,8,8,A0,0");
        BOOST_CHECK(pdn::game_type(variants::brazilian) == "26,W,8,8,A0,0");
        BOOST_CHECK(pdn::game_type(variants::canadian) == "27,W,12,12,N2,0");
        BOOST_CHECK(pdn::game_type(variants::czech) == "29,W,8,8,A0,0");
        BOOST_CHECK(pdn::game_type(variants::frisian) == "40,W,10,10,N2,0");
        BOOST_CHECK(pdn::game_type(variants::spanish) == "24,W,8,8,N1,1");
}

BOOST_AUTO_TEST_CASE(HasTheResultsOfTheStandard)
{
        BOOST_CHECK_EQUAL(pdn::result(variants::international, +1), "2-0");
        BOOST_CHECK_EQUAL(pdn::result(variants::international, 0), "1-1");
        BOOST_CHECK_EQUAL(pdn::result(variants::international, -1), "0-2");
        BOOST_CHECK_EQUAL(pdn::result(variants::checkers, +1), "1-0");
        BOOST_CHECK_EQUAL(pdn::result(variants::checkers, 0), "1/2-1/2");
        BOOST_CHECK_EQUAL(pdn::result(variants::checkers, -1), "0-1");
        BOOST_CHECK_EQUAL(pdn::result(variants::checkers, std::nullopt), "*");
}

// No two actions of a position are written alike, and each is read back as itself.
BOOST_AUTO_TEST_CASE_TEMPLATE(ReadsWhatItWrites, T, all_variants) // NOLINT(readability-function-cognitive-complexity): the macros of the checks
{
        static constexpr auto const& V = T::value;
        constexpr auto num_games       = 20;
        constexpr auto max_plies       = 120;

        auto random = std::mt19937(); // NOLINT(bugprone-random-generator-seed,cert-msc32-c,cert-msc51-cpp): the same games on every run
        for (auto const n : std::views::iota(0, num_games)) {
                auto l = pdn::line<V>(); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                auto s = l.start;
                for ([[maybe_unused]] auto const ply : std::views::iota(0, max_plies)) {
                        auto const actions = basic_successor<V>::actions(s); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                        if (actions.empty()) {
                                break;
                        }
                        for (auto const& a : actions) {
                                BOOST_TEST_CONTEXT(pdn::write<>()(s) << ' ' << pdn::write_action<V>(s, a)) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                                {
                                        BOOST_CHECK(pdn::read_action<V>(s, pdn::write_action<V>(s, a)) == a); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                                }
                        }
                        l.actions.push_back(actions[random() % actions.size()]);
                        s.make(l.actions.back());
                }
                auto const again = pdn::read_line<V>(pdn::read_games(std::format("{:pdn}", pdn::to_game(l))).front()); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                BOOST_TEST_CONTEXT(n)
                {
                        BOOST_CHECK(again.start == l.start);
                        BOOST_CHECK(again.actions == l.actions);
                        BOOST_CHECK(again.rest.empty());
                }
        }
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
