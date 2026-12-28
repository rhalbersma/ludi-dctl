//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/detail/game/draw.hpp> // is_endgame, max_balance_moves, max_reversible_moves
#include <ludi/dctl/game.hpp>             // draw_type, draws, draws_def, endgames, record, repetitions
#include <ludi/dctl/search.hpp>           // search
#include <ludi/dctl/state.hpp>            // state
#include <ludi/dctl/transition.hpp>       // successor
#include <ludi/dctl/ui/hub.hpp>           // read_action
#include <ludi/dctl/ui/pdn.hpp>           // read
#include <ludi/dctl/variant.hpp>          // variant, variants
#include <boost/test/unit_test.hpp>       // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_REQUIRE
#include <cstddef>                        // size_t
#include <initializer_list>               // initializer_list
#include <optional>                       // nullopt, optional
#include <string_view>                    // string_view
#include <utility>                        // pair

namespace {

using namespace ludi::dctl;

constexpr auto hash_size = 1UZ << 12U; // NOLINT(readability-magic-numbers)

// A game with certain draws, that takes its actions as text.
template<variant const& V, draws_def D>
class played
{
        using transition = successor<V>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using state_type = state<V>;     // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

public:
        record<state_type> game;

        explicit played(std::string_view fen)
                : game(pdn::read<V>{}(fen), D) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        {}

        auto make(std::initializer_list<std::string_view> actions)
                -> played&
        {
                for (auto const text : actions) {
                        auto const a = hub::read_action(transition::actions(game.state()), text);
                        BOOST_REQUIRE(a);
                        if (a) {
                                game.make(transition(), *a);
                        }
                }
                return *this;
        }

        [[nodiscard]] auto draw() const
                -> std::optional<draw_type>
        {
                return game.draw(transition());
        }

        // The score of a search to a depth that knows of the game so far.
        [[nodiscard]] auto score(int depth) const
                -> int
        {
                auto s = search<state_type>();
                s.resize_hash(hash_size);
                return s.deepen(transition(), game, {.first = 1, .last = depth}, [](std::size_t) -> bool { return false; }, [](auto const&) -> bool { return true; }).value;
        }
};

using international = played<variants::international, draws::international>;
using undrawn       = played<variants::international, draws::none>;
using frisian       = played<variants::frisian, draws::frisian>;
using italian       = played<variants::italian, draws::italian>;
using czech         = played<variants::czech, draws::czech>;
using pool          = played<variants::pool, draws::pool>;
using russian       = played<variants::russian, draws::russian>;
using spanish       = played<variants::spanish, draws::spanish>;

[[nodiscard]] auto max_moves(draws_def const& d, auto const& s)
        -> int
{
        auto result = 0;
        for (auto const& e : d.endgames) {
                if (detail::is_endgame(e, s) and (result == 0 or e.max_moves < result)) {
                        result = e.max_moves;
                }
        }
        return result;
}

BOOST_AUTO_TEST_SUITE(Record)

BOOST_AUTO_TEST_CASE(TheThirdOccurrenceIsADraw)
{
        auto g = international("W:WK47,K48,31:BK5,16");
        g.make({"48-25", "5-10", "25-48", "10-5"});
        BOOST_CHECK_EQUAL(g.game.count(), 2);
        BOOST_CHECK(g.draw() == std::nullopt);
        g.make({"48-25", "5-10", "25-48", "10-5"});
        BOOST_CHECK(g.draw() == draw_type::repetition);
        g.game.undo();
        BOOST_CHECK(g.draw() == std::nullopt);
}

// The same rules and the same actions, and yet another end: the draws are a choice of their own.
// 1.1.9.3 of the rules of 2025.
BOOST_AUTO_TEST_CASE(TheThirdOccurrenceIsADrawInItalianDraughts)
{
        auto g = italian("W:WK32:BK1");
        g.make({"32-28", "1-5", "28-32", "5-1", "32-28", "1-5", "28-32"});
        BOOST_CHECK(not g.draw());
        g.make({"5-1"});
        BOOST_CHECK(g.draw() == draw_type::repetition);
        static_assert(variants::italian.draws == draws::italian);
}

BOOST_AUTO_TEST_CASE(AGameHasTheDrawsThatItWasGiven)
{
        auto g                = undrawn("W:WK47,K48:BK5");
        constexpr auto rounds = 20;
        for (auto i = 0; i < rounds; ++i) {
                g.make({"48-25", "5-10", "25-48", "10-5"});
        }
        BOOST_CHECK_EQUAL(g.game.count(), rounds + 1);
        BOOST_CHECK_EQUAL(g.game.reversible_moves(), 4 * rounds);
        BOOST_CHECK(g.draw() == std::nullopt);
        BOOST_CHECK_GT(g.score(3), 0);

        static_assert(variants::international.draws == draws::international);
        static_assert(variants::frisian.draws == draws::frisian);
        static_assert(variants::kingscourt.draws == draws::none and variants::breakthrough.draws == draws::none);
        static_assert((draws::frisian | repetitions{3}).max_repetitions == 3);
        static_assert(draws::frisian - endgames == draws::none);
}

BOOST_AUTO_TEST_CASE(TwentyFiveKingMovesEachAreADraw)
{
        auto g                = played<variants::international, (draws::international | repetitions{0})>("W:WK47,K48,31:BK5,16");
        constexpr auto rounds = 12;
        for (auto i = 0; i < rounds; ++i) {
                g.make({"48-25", "5-10", "25-48", "10-5"});
        }
        g.make({"48-25"});
        BOOST_CHECK(g.draw() == std::nullopt);
        g.make({"5-10"});
        BOOST_CHECK(g.draw() == draw_type::no_progress);
}

BOOST_AUTO_TEST_CASE(AMoveByAPawnLeavesNothingToRepeat)
{
        auto g = international("W:WK47,K48,31:BK5,16");
        g.make({"48-25", "5-10", "25-48", "10-5"});
        BOOST_CHECK_EQUAL(g.game.reversible_moves(), 4);
        g.make({"31-27"});
        BOOST_CHECK_EQUAL(g.game.reversible_moves(), 0);
        BOOST_CHECK_EQUAL(g.game.count(), 1);
}

BOOST_AUTO_TEST_CASE(TheEndgamesAgainstALoneKingHaveALimit)
{
        // Three pieces have sixteen moves, and two have five.
        BOOST_CHECK_EQUAL(max_moves(draws::international, international("W:WK45,K47,31:BK6").game.state()), 32);
        BOOST_CHECK_EQUAL(max_moves(draws::international, international("W:WK45,K47,31:BK5").game.state()), 10); // on the main diagonal
        BOOST_CHECK_EQUAL(max_moves(draws::international, international("W:WK5:BK46,K47").game.state()), 10);
        BOOST_CHECK_EQUAL(max_moves(draws::international, international("W:WK5:BK46").game.state()), 10);
        BOOST_CHECK_EQUAL(max_moves(draws::international, international("W:W31,32:BK5").game.state()), 0);
        BOOST_CHECK_EQUAL(max_moves(draws::international, international("W:WK46,K47,K48,K49:BK5").game.state()), 0);
        BOOST_CHECK_EQUAL(max_moves(draws::international - endgames, international("W:WK46,K47:BK5").game.state()), 0);

        BOOST_CHECK_EQUAL(max_moves(draws::frisian, frisian("W:WK46,K47:BK5").game.state()), 14);
        BOOST_CHECK_EQUAL(max_moves(draws::frisian, frisian("W:WK46,31:BK5").game.state()), 0);

        auto g = international("W:WK47,K48:BK5");
        g.make({"48-25", "5-10", "25-48", "10-5", "48-43", "5-10", "43-48", "10-4", "48-25"});
        BOOST_CHECK_EQUAL(g.game.endgame_moves(0), 9);
        BOOST_CHECK(g.draw() == std::nullopt);
        g.make({"4-10"});
        BOOST_CHECK(g.draw() == draw_type::endgame_limit);
}

// 6.3: the sixteen moves go on while the five on the main diagonal start again, and after a piece is taken.
BOOST_AUTO_TEST_CASE(TheSixteenMovesGoOnWhereverTheLoneKingIs)
{
        // The lone king comes onto the main diagonal at 28, and leaves it again.
        auto g = international("W:WK45,K47,K48:BK6");
        g.make({"47-36", "6-28", "36-47"});
        BOOST_CHECK_EQUAL(g.game.endgame_moves(1), 3);
        BOOST_CHECK_EQUAL(g.game.endgame_moves(2), 1);
        g.make({"28-6"});
        BOOST_CHECK_EQUAL(g.game.endgame_moves(1), 4);
        BOOST_CHECK_EQUAL(g.game.endgame_moves(2), 0);

        auto h = international("W:WK45,K47,16:BK6");
        h.make({"47-36", "6-1", "36-47", "1-6", "16-11", "6x17x11"});
        BOOST_CHECK_EQUAL(h.game.endgame_moves(0), 0);
        BOOST_CHECK_EQUAL(h.game.endgame_moves(1), 6);
}

// The main diagonal goes from a1, which is 29, by way of d4, which is 18, to h8, which is 4.
BOOST_AUTO_TEST_CASE(ThreeCzechKingsHaveLessTimeAgainstOneOnTheMainDiagonal)
{
        auto const limit = [](std::string_view fen) -> int { return max_moves(draws::czech, czech(fen).game.state()); };
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,K31:BK29"), 10);
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,K31:BK18"), 10);
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,K31:BK4"), 10);
        BOOST_CHECK_EQUAL(limit("B:WK18:BK1,K2,K5"), 10);
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,K31:BK1"), 0);
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,23:BK18"), 0);
        BOOST_CHECK_EQUAL(limit("W:WK18,K30,K31,K32:BK4"), 0);

        // With two pieces it does not matter where the lone king is, but one of them has to be a king.
        BOOST_CHECK_EQUAL(limit("W:WK21,K30:BK1"), 10);
        BOOST_CHECK_EQUAL(limit("W:WK21,22:BK1"), 10);
        BOOST_CHECK_EQUAL(limit("W:WK21:BK1"), 10);
        BOOST_CHECK_EQUAL(limit("W:W21,22:BK1"), 0);
        static_assert(variants::czech.draws == draws::czech);
}

BOOST_AUTO_TEST_CASE(ALoneCzechKingThatLeavesTheMainDiagonalStartsTheCountAgain)
{
        auto g = czech("W:WK21,K30,K31:BK4");
        g.make({"31-27", "4-8", "27-31", "8-11", "31-27", "11-8", "27-24", "8-4", "24-28"});
        BOOST_CHECK_EQUAL(g.game.endgame_moves(1), 9);
        BOOST_CHECK(not g.draw());

        auto stays = g;
        stays.make({"4-8"});
        BOOST_CHECK(stays.draw() == draw_type::endgame_limit);

        auto leaves = czech("W:WK21,K30,K31:BK4");
        leaves.make({"31-27", "4-8", "27-31", "8-12"});
        BOOST_CHECK_EQUAL(leaves.game.endgame_moves(1), 0);
}

// Three kings on the clock that become two have the same number of moves, but it is another endgame.
BOOST_AUTO_TEST_CASE(ACaptureByALoneCzechKingStartsTheCountAgain)
{
        auto g = czech("W:WK15,K28,K32:BK4");
        g.make({"28-24"});
        BOOST_CHECK_EQUAL(g.game.endgame_moves(1), 1);
        g.make({"4x18x15"});
        BOOST_CHECK_EQUAL(max_moves(draws::czech, g.game.state()), 10);
        BOOST_CHECK_EQUAL(g.game.endgame_moves(1), 0);
}

BOOST_AUTO_TEST_CASE(TheRussianAndBrazilianRulebookIsTheSame)
{
        static_assert(variants::russian.draws == draws::russian);
        static_assert(variants::brazilian.draws == draws::russian);
        static_assert(variants::spanish.draws == draws::spanish);

        // Unlike in Czech draughts, pawns may be among the three pieces against a king on the main diagonal.
        auto const limit = [](std::string_view fen) -> int { return max_moves(draws::russian, russian(fen).game.state()); };
        BOOST_CHECK_EQUAL(limit("W:WK21,30,31:BK4"), 10);
        BOOST_CHECK_EQUAL(limit("W:WK21,30,31:BK1"), 0);
        BOOST_CHECK_EQUAL(limit("W:WK21,30:BK1"), 10);
}

BOOST_AUTO_TEST_CASE(TheMaterialOfARussianEndgameMayNotStayTheSameForever)
{
        auto const limit = [](std::string_view fen) -> int { return detail::max_balance_moves(draws::russian, russian(fen).game.state()); };
        BOOST_CHECK_EQUAL(limit("W:WK29,30:BK1,2"), 60);
        BOOST_CHECK_EQUAL(limit("W:WK29,30,31:BK1,2"), 60);
        BOOST_CHECK_EQUAL(limit("W:WK29,30,31:BK1,2,3"), 120);
        BOOST_CHECK_EQUAL(limit("W:WK29,30,31,32:BK1,2,3"), 120);
        BOOST_CHECK_EQUAL(limit("W:WK29,30,31,32:BK1,2,3,4"), 0);
        BOOST_CHECK_EQUAL(limit("W:WK29,30:B1,2"), 0);

        // A pawn that moves starts the count of reversible moves again, but not this one. Only a promotion does.
        auto g = russian("W:WK32,21:BK1,12");
        g.make({"32-28", "1-5", "21-17"});
        BOOST_CHECK_EQUAL(g.game.reversible_moves(), 0);
        BOOST_CHECK_EQUAL(g.game.balance_moves(), 3);
        g.make({"5-1", "17-13", "1-5", "13-9", "5x14x9"});
        BOOST_CHECK_EQUAL(g.game.balance_moves(), 0);
}

BOOST_AUTO_TEST_CASE(ThreeSpanishKingsOnTheRiverHaveTwelveMoves)
{
        auto const limits = [](std::string_view fen) -> std::pair<int, int> {
                auto const g = spanish(fen);
                return {max_moves(draws::spanish, g.game.state()), detail::max_reversible_moves(draws::spanish, g.game.state())};
        };
        BOOST_CHECK(limits("W:WK1,K2,K3:BK31") == std::pair(24, 0));
        BOOST_CHECK(limits("W:WK2,K3,K4:BK31") == std::pair(0, 40));
        BOOST_CHECK(limits("W:WK2,K3,K4:BK1") == std::pair(0, 40));

        // The 20 moves are for endgames with four pieces a side at the most.
        BOOST_CHECK(limits("W:WK1,K2,K3,K4:BK32") == std::pair(0, 40));
        BOOST_CHECK(limits("W:WK1,K2,K3,K4,5:BK32") == std::pair(0, 0));
}

BOOST_AUTO_TEST_CASE(ThreePoolKingsHaveThirteenMovesOrFiveAgainstOne)
{
        auto const limit = [](std::string_view fen) -> int { return max_moves(draws::pool, pool(fen).game.state()); };
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,K31:BK1"), 26);
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,K31:BK4"), 10);
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,K31:BK29"), 10);
        BOOST_CHECK_EQUAL(limit("B:WK18:BK1,K2,K5"), 10);

        // Only four kings make one of these endgames.
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,23:BK1"), 0);
        BOOST_CHECK_EQUAL(limit("W:WK21,K30:BK1"), 0);
        BOOST_CHECK_EQUAL(limit("W:WK21,K30,K31,K32:BK1"), 0);
        BOOST_CHECK_EQUAL(detail::max_reversible_moves(draws::pool, pool("W:WK21,K30:BK1").game.state()), 60);
        static_assert(variants::pool.draws == draws::pool);
}

BOOST_AUTO_TEST_CASE(OneFrisianKingEachIsADraw)
{
        BOOST_CHECK(frisian("W:WK46:BK4").draw() == draw_type::lone_kings);
        BOOST_CHECK(international("W:WK46:BK4").draw() == std::nullopt);
        BOOST_CHECK(frisian("W:WK46:BK41").draw() == std::nullopt); // there is a capture
}

// Black gives up a king for the last one of White, which takes until its next move. On its seventh move that is too late.
BOOST_AUTO_TEST_CASE(TwoFrisianKingsHaveSevenMovesToWinIn)
{
        auto g = frisian("B:WK1:BK4,K5");
        g.make({"4-9", "1-6", "9-4", "6-1", "4-9", "1-6", "9-4", "6-1"});
        BOOST_CHECK_GT(g.score(3), 0);
        g.make({"4-31", "1x41x31"});
        BOOST_CHECK_EQUAL(g.game.endgame_moves(0), 10);
        BOOST_CHECK(g.draw() == std::nullopt);

        auto h = frisian("B:WK1:BK4,K5");
        h.make({"4-9", "1-6", "9-4", "6-1", "4-9", "1-6", "9-4", "6-1", "4-9", "1-6", "9-4", "6-1"});
        BOOST_CHECK(h.draw() == std::nullopt);
        BOOST_CHECK_EQUAL(h.score(3), 0);
        h.make({"4-31", "1x41x31"});
        BOOST_CHECK_EQUAL(h.game.endgame_moves(0), 14);
        BOOST_CHECK(h.draw() == draw_type::endgame_limit);

        // Without two kings against one before it, there is nothing to count.
        auto const i = frisian("W:WK46:BK41");
        BOOST_CHECK_EQUAL(i.game.endgame_moves(0), 0);
        BOOST_CHECK(i.draw() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(ASearchSeesTheDrawsOfTheGameSoFar)
{
        // White is a king ahead, until both sides have only one move left to win with.
        auto g = international("W:WK47,K48:BK5");
        BOOST_CHECK_GT(g.score(3), 0);
        g.make({"48-25", "5-10", "25-48", "10-5", "48-43", "5-10", "43-48", "10-4"});
        BOOST_CHECK_GT(g.score(1), 0);
        BOOST_CHECK_EQUAL(g.score(3), 0);
}

BOOST_AUTO_TEST_CASE(ASearchOfAStateAloneKnowsOfNoDraws)
{
        using state_type = state<variants::international>;
        auto const g     = international("W:WK47,K48:BK5").make({"48-25", "5-10", "25-48", "10-5", "48-43", "5-10", "43-48", "10-4"});
        auto s           = search<state_type>();
        s.resize_hash(hash_size);
        auto const found = s.deepen(successor<variants::international>(), g.game.state(), {.first = 1, .last = 3}, [](std::size_t) -> bool { return false; }, [](auto const&) -> bool { return true; });
        BOOST_CHECK_GT(found.value, 0);
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
