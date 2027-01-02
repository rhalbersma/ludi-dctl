//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <dref/game.hpp>            // all_variants, verdict
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_REQUIRE, BOOST_TEST_CONTEXT
#include <cstddef>                  // size_t
#include <random>                   // minstd_rand
#include <set>                      // set
#include <string>                   // string
#include <utility>                  // pair
#include <vector>                   // vector

namespace {

BOOST_AUTO_TEST_SUITE(DrefGames)

// Plays games at random, and checks at each position what a program that referees a game relies on.
BOOST_AUTO_TEST_CASE(EveryVariantGoesFromStartToEndAndBack) // NOLINT(readability-function-cognitive-complexity): the macros of the checks
{
        auto random              = std::minstd_rand(1); // NOLINT(cert-msc32-c,cert-msc51-cpp,bugprone-random-generator-seed): the same games every run
        constexpr auto num_games = 5;
        for (auto const& e : dref::all_variants()) {
                BOOST_TEST_CONTEXT(e.name)
                {
                        for (auto n = 0; n < num_games; ++n) {
                                auto const g  = e.create();
                                auto const at = [&] -> std::pair<std::string, std::string> { return {g->fen(), g->hub_position()}; };
                                auto before   = std::vector<std::pair<std::string, std::string>>();
                                while (g->judge().winner == dref::verdict::none) {
                                        BOOST_CHECK_EQUAL(g->judge().reason, "");
                                        auto const num_moves = g->num_moves();
                                        BOOST_REQUIRE(num_moves > 0);
                                        auto texts = std::set<std::string>();
                                        for (auto m = 0; m < num_moves; ++m) {
                                                auto const hub = g->hub(m);
                                                BOOST_CHECK(texts.insert(hub).second);
                                                BOOST_CHECK(g->find(hub) == m);
                                                BOOST_CHECK(g->find(g->pdn(m)) == m);
                                                auto const side = g->squares();
                                                auto const from = static_cast<std::size_t>(g->from(m));
                                                BOOST_REQUIRE(from < side.size());
                                                BOOST_CHECK((side[0] == 'W') == (side[from] == 'w' or side[from] == 'W'));
                                                BOOST_CHECK(1 <= g->dest(m) and g->dest(m) <= e.num_squares);
                                        }
                                        // Somebody else reads the same position from its text.
                                        auto const other = e.create();
                                        BOOST_REQUIRE(other->set_fen(g->fen()));
                                        BOOST_CHECK_EQUAL(other->squares(), g->squares());
                                        BOOST_CHECK_EQUAL(other->num_moves(), num_moves);

                                        before.push_back(at());
                                        g->make(static_cast<int>(random() % static_cast<unsigned>(num_moves)));
                                }
                                BOOST_CHECK(not g->judge().reason.empty());
                                while (not before.empty()) {
                                        BOOST_REQUIRE(g->undo());
                                        BOOST_CHECK(at() == before.back());
                                        before.pop_back();
                                }
                                BOOST_CHECK(not g->undo());
                        }
                }
        }
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
