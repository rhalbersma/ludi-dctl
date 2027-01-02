//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <dref/game.hpp>            // all_variants, find_variant
#include <dref/play.hpp>            // create, play
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_REQUIRE, BOOST_TEST_CONTEXT
#include <set>                      // set
#include <string>                   // string
#include <string_view>              // string_view
#include <utility>                  // cmp_equal, pair

namespace {

BOOST_AUTO_TEST_SUITE(DrefVariants)

BOOST_AUTO_TEST_CASE(EveryVariantHasThreeGoals)
{
        auto const all = dref::all_variants();
        BOOST_REQUIRE(all.size() == 36);
        for (auto v = 0UZ; v < all.size(); v += 3) {
                auto const name = std::string(all[v].name);
                BOOST_CHECK(not name.contains('-'));
                BOOST_CHECK_EQUAL(all[v + 1].name, name + "-giveaway");
                BOOST_CHECK_EQUAL(all[v + 2].name, name + "-breakthrough");
        }
}

BOOST_AUTO_TEST_CASE(AVariantIsFoundByAnyOfItsNames)
{
        for (auto const& e : dref::all_variants()) {
                BOOST_CHECK(dref::find_variant(e.name) == &e);
        }
        auto const found = [](std::string_view name) -> std::string_view { return dref::find_variant(name)->name; };
        BOOST_CHECK_EQUAL(found("normal"), "international");
        BOOST_CHECK_EQUAL(found("losing"), "international-giveaway");
        BOOST_CHECK_EQUAL(found("bt"), "international-breakthrough");
        BOOST_CHECK_EQUAL(found("breakthrough"), "international-breakthrough");
        BOOST_CHECK_EQUAL(found("suicide"), "checkers-giveaway");
        BOOST_CHECK_EQUAL(found("suicidecheckers"), "checkers-giveaway");
        BOOST_CHECK_EQUAL(found("kingscourt"), "checkers-breakthrough");
        for (auto const* const name : {"", "chess", "chess-giveaway"}) {
                BOOST_CHECK(dref::find_variant(name) == nullptr);
        }
}

BOOST_AUTO_TEST_CASE(AVariantHasTheGameTypeOfPdn)
{
        auto const game_type = [](std::string_view name) -> std::string { return dref::find_variant(name)->game_type(); };
        BOOST_CHECK_EQUAL(game_type("international"), "20,W,10,10,N2,0");
        BOOST_CHECK_EQUAL(game_type("checkers"), "21,B,8,8,N1,0");
        BOOST_CHECK_EQUAL(game_type("russian"), "25,W,8,8,A0,0");
}

BOOST_AUTO_TEST_CASE(EverySquareHasAPlaceOfItsOwn) // NOLINT(readability-function-cognitive-complexity): the macros of the checks
{
        for (auto const& e : dref::all_variants()) {
                BOOST_TEST_CONTEXT(e.name)
                {
                        BOOST_CHECK_EQUAL(e.width * e.height, 2 * e.num_squares);
                        auto taken = std::set<std::pair<int, int>>();
                        for (auto sq = 1; sq <= e.num_squares; ++sq) {
                                auto const at = e.locate(sq);
                                BOOST_CHECK(0 <= at.column and at.column < e.width);
                                BOOST_CHECK(0 <= at.row and at.row < e.height);
                                taken.insert({at.column, at.row});
                        }
                        BOOST_CHECK(std::cmp_equal(taken.size(), e.num_squares));
                }
        }
}

BOOST_AUTO_TEST_CASE(ATextThatIsNoLegalMoveIsNotFound)
{
        auto const g = test::create("international");
        for (auto const* const text : {"", "junk", "28-22", "31-27-22", "99999999999999999999-1"}) {
                BOOST_CHECK(not g->find(text));
        }
}

BOOST_AUTO_TEST_CASE(APositionThatIsNotLegalChangesNothing)
{
        auto const g = test::create("international");
        BOOST_REQUIRE(test::play(*g, "32-28 19-23"));
        auto const before = g->fen();
        for (auto const* const fen : {"", "junk", "X:W31:B20", "W:W99:B1", "W:W31:B31"}) {
                BOOST_TEST_CONTEXT(fen)
                {
                        BOOST_CHECK(not g->set_fen(fen));
                        BOOST_CHECK_EQUAL(g->fen(), before);
                }
        }
        BOOST_CHECK(g->undo());
}

BOOST_AUTO_TEST_CASE(ACopyIsAGameOfItsOwn)
{
        auto const g = test::create("russian");
        BOOST_REQUIRE(test::play(*g, "c3-d4"));
        auto const copy = g->clone();
        BOOST_CHECK_EQUAL(copy->fen(), g->fen());
        BOOST_CHECK(copy->undo());
        BOOST_CHECK(copy->fen() != g->fen());
        BOOST_CHECK(not copy->undo());
        BOOST_CHECK(g->undo());
        BOOST_CHECK_EQUAL(copy->fen(), g->fen());
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
