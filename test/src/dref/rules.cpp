//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <dref/game.hpp>            // find_variant, verdict
#include <dref/play.hpp>            // create, play
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_REQUIRE, BOOST_TEST_CONTEXT
#include <array>                    // array
#include <vector>                   // vector

namespace {

BOOST_AUTO_TEST_SUITE(DrefRules)

// Where the first square is and where the last one, with the men of white at the bottom.
BOOST_AUTO_TEST_CASE(TheSquaresAreNumberedAsInTheRulebooks)
{
        struct numbering
        {
                char const* variant;
                std::array<int, 2> first;
                std::array<int, 2> last;
        };

        for (auto const& n : std::array{
                     numbering{.variant = "international", .first = {1, 9}, .last = {8, 0}},
                     numbering{.variant = "frisian", .first = {1, 9}, .last = {8, 0}},
                     numbering{.variant = "checkers", .first = {1, 7}, .last = {6, 0}},
                     numbering{.variant = "italian", .first = {0, 7}, .last = {7, 0}},
                     numbering{.variant = "spanish", .first = {7, 0}, .last = {0, 7}},
             }) {
                BOOST_TEST_CONTEXT(n.variant)
                {
                        auto const& e    = *dref::find_variant(n.variant);
                        auto const first = e.locate(1);
                        auto const last  = e.locate(e.num_squares);
                        BOOST_CHECK((std::array{first.column, first.row} == n.first));
                        BOOST_CHECK((std::array{last.column, last.row} == n.last));
                }
        }
}

BOOST_AUTO_TEST_CASE(ACaptureNamesAllThatItTakes)
{
        auto const g = test::create("international", "W:W28:B22,12");
        BOOST_REQUIRE(g != nullptr);
        BOOST_REQUIRE(g->num_moves() == 1);
        BOOST_CHECK_EQUAL(g->hub(0), "28x8x12x22");
        BOOST_CHECK_EQUAL(g->pdn(0), "28x8");
        BOOST_CHECK_EQUAL(g->from(0), 28);
        BOOST_CHECK_EQUAL(g->dest(0), 8);
}

BOOST_AUTO_TEST_CASE(TheRulesEndAGame)
{
        struct example
        {
                char const* variant;
                char const* fen;
                char const* moves;
                dref::verdict winner;
                char const* reason;
        };

        for (auto const& e : std::vector<example>{
                     {.variant = "international", .fen = "W:W28:B22", .moves = "28x17", .winner = dref::verdict::white, .reason = "no moves left"},
                     {.variant = "international", .fen = "B:W28:B22", .moves = "22x33", .winner = dref::verdict::black, .reason = "no moves left"},
                     {.variant = "international", .fen = "W:WK28,K1:BK5", .moves = "", .winner = dref::verdict::none, .reason = ""},
                     {.variant = "frisian", .fen = "W:WK46:BK4", .moves = "", .winner = dref::verdict::draw, .reason = "one king each"},
                     {.variant = "international", .fen = "W:WK46,K47:BK1,K2", .moves = "46-41 1-7 41-46 7-1 46-41 1-7 41-46 7-1", .winner = dref::verdict::draw, .reason = "3-fold repetition"},
                     {.variant = "international-giveaway", .fen = "W:W28:B22", .moves = "28x17", .winner = dref::verdict::black, .reason = "no moves left"},
                     {.variant = "international-breakthrough", .fen = "W:W7:B40", .moves = "7-1", .winner = dref::verdict::white, .reason = "the first king"},
                     {.variant = "checkers-giveaway", .fen = "B:B14:W18", .moves = "14x23", .winner = dref::verdict::white, .reason = "no moves left"},
                     {.variant = "checkers-breakthrough", .fen = "B:B25:W12", .moves = "25-30", .winner = dref::verdict::black, .reason = "the first king"},
                     // A lone king loses its last piece here, and draws in the game with the usual goal.
                     {.variant = "frisian-giveaway", .fen = "W:WK1:BK45", .moves = "1-6", .winner = dref::verdict::none, .reason = ""},
                     {.variant = "russian", .fen = "W:WK29,22,24:BK4,5", .moves = "29-25 4-15 24-20 15-10 25-21 10-15 21-25 15-28 25-30 28-15 22-17 15-4 30-21 4-8 21-30 8-12 30-21 12-30 17-13 30-23 21-30 23-14 30-25 14-3 25-22 3-7 22-4 7-2 4-29 2-6 29-18 6-2 18-25 2-6 25-18 6-19 18-29 19-12 29-15 12-23 15-29 23-14 29-15 14-21 20-16 21-30 15-19 30-21 19-24 21-3 24-27 3-21 27-24 21-30 24-19 30-25 19-24 25-22 24-31 5-9", .winner = dref::verdict::draw, .reason = "the limit without captures and promotions"},
                     {.variant = "checkers", .fen = "B:BK1:WK32", .moves = "1-6 32-28 6-1 28-32 1-6 32-28 6-9 28-32 9-13 32-27 13-9 27-31 9-6 31-26 6-9 26-23 9-13 23-18 13-9 18-23 9-13 23-27 13-9 27-31 9-14 31-27 14-18 27-32 18-15 32-28 15-19 28-32 19-15 32-27 15-10 27-32 10-7 32-28 7-10 28-24 10-14 24-19 14-10 19-24 10-7 24-20 7-3 20-24 3-7 24-19 7-10 19-23 10-6 23-26 6-9 26-22 9-13 22-26 13-17 26-31 17-21 31-27 21-17 27-32 17-21 32-27 21-25 27-24 25-22 24-20 22-17 20-24 17-22 24-19 22-17 19-16 17-14 16-11 14-9 11-7", .winner = dref::verdict::draw, .reason = "80 plies without progress"},
             }) {
                BOOST_TEST_CONTEXT(e.variant << ' ' << e.fen)
                {
                        auto const g = test::create(e.variant, e.fen);
                        BOOST_REQUIRE(g != nullptr);
                        BOOST_REQUIRE(test::play(*g, e.moves));
                        BOOST_CHECK(g->judge().winner == e.winner);
                        BOOST_CHECK_EQUAL(g->judge().reason, e.reason);
                }
        }
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
