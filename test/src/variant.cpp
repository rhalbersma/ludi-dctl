//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/board.hpp>      // board, boards
#include <ludi/dctl/game.hpp>       // draws, endgames, goals, repetitions
#include <ludi/dctl/rules.hpp>      // rules
#include <ludi/dctl/state.hpp>      // basic_state, initial_state, variant_board
#include <ludi/dctl/transition.hpp> // basic_successor
#include <ludi/dctl/ui/pdn.hpp>     // read
#include <ludi/dctl/variant.hpp>    // variant, variants
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK
#include <concepts>                 // same_as
#include <string_view>              // string_view

namespace {

using namespace ludi::dctl;

template<variant const& V>
[[nodiscard]] auto starts_from(std::string_view fen)
        -> bool
{
        return initial_state<V>() == pdn::read<V>{}(fen); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
}

BOOST_AUTO_TEST_SUITE(Variant)

BOOST_AUTO_TEST_CASE(AGameStartsFromItsSetup)
{
        BOOST_CHECK(starts_from<variants::international>("W:W31-50:B1-20"));
        BOOST_CHECK(starts_from<variants::canadian>("W:W43-72:B1-30"));
        BOOST_CHECK(starts_from<variants::frisian>("W:W31-50:B1-20"));
        BOOST_CHECK(starts_from<variants::frysk>("W:W46-50:B1-5"));
        BOOST_CHECK(starts_from<variants::checkers>("B:W21-32:B1-12"));
        BOOST_CHECK(starts_from<variants::kingscourt>("B:W21-32:B1-12"));
        BOOST_CHECK(starts_from<variants::pool>("B:W21-32:B1-12"));
        BOOST_CHECK(starts_from<variants::italian>("W:W21-32:B1-12"));
        BOOST_CHECK(starts_from<variants::thai>("W:W25-32:B1-8"));
}

BOOST_AUTO_TEST_CASE(OnlyRulesAndBoardMakeStatesAndActions)
{
        static_assert(std::same_as<basic_state<variants::frysk>, basic_state<variants::frisian>>);
        static_assert(std::same_as<basic_state<variants::suicide>, basic_state<variants::checkers>>);
        static_assert(std::same_as<basic_successor<variants::kingscourt>, basic_successor<variants::checkers>>);
        static_assert(std::same_as<basic_successor<variants::checkers>, basic_successor<basic_state<variants::checkers>::spec>>);
        static_assert(not std::same_as<basic_state<variants::pool>, basic_state<variants::checkers>>);
        static_assert(not std::same_as<basic_state<variants::killer>, basic_state<variants::international>>);
        BOOST_CHECK(true);
}

// The variants of Frisian rules on boards of an even and an odd width, on which nothing has to say how to pad them.
constexpr auto frisian_06x06 = rules::frisian | boards::micro;
constexpr auto frisian_09x10 = rules::frisian | board{.region = ludi::geom::rect(9, 10)};

BOOST_AUTO_TEST_CASE(TheRulesDecideThePaddingOfTheBoard)
{
        static_assert(boards::frisian == boards::international);
        static_assert(variant_board<variants::international>::padding_width == 1);
        static_assert(variant_board<variants::frisian>::padding_width == 3);
        static_assert(variant_board<frisian_06x06>::padding_width == 3);
        static_assert(variant_board<frisian_09x10>::padding_width == 2);
        BOOST_CHECK(true);
}

BOOST_AUTO_TEST_CASE(AVariantIsPutTogetherFromItsParts)
{
        static_assert((rules::russian | boards::russian | draws::russian) == variants::russian);
        static_assert((rules::russian | boards::russian) == variant{.rules = rules::russian, .board = boards::russian});
        static_assert((variants::frisian | rules::international | boards::international | draws::international) == variants::international);
        BOOST_CHECK(true);
}

BOOST_AUTO_TEST_CASE(OnePartOfAVariantChangesOnItsOwn)
{
        static_assert((variants::frysk | variants::frisian.setup) == variants::frisian);
        static_assert(variants::frisian - endgames == (variants::frisian | draws::none));
        static_assert((variants::frisian | repetitions{3}) == (variants::frisian | (draws::frisian | repetitions{3})));
        static_assert((variants::kingscourt | draws::checkers) == (variants::checkers | goals::first_king));
        BOOST_CHECK(true);
}

BOOST_AUTO_TEST_CASE(GoalsAreAddedAndTakenAway)
{
        static_assert(variants::suicide - goals::misere == variants::checkers);
        static_assert(variants::checkers - goals::misere == variants::checkers);
        static_assert(((variants::kingscourt - goals::first_king) | draws::checkers) == variants::checkers);
        static_assert((variants::checkers | goals::misere).goals == goals::giveaway);
        static_assert((variants::checkers | goals::first_king).goals == goals::breakthrough);
        static_assert((variants::checkers | goals::standard) == variants::checkers);
        static_assert((variants::checkers | goals::first_king | goals::misere) == (variants::checkers | (goals::first_king | goals::misere)));
        BOOST_CHECK(true);
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
