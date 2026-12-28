//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/action.hpp>     // IWYU pragma: keep; formatter
#include <ludi/dctl/state.hpp>      // initial_state
#include <ludi/dctl/transition.hpp> // basic_successor
#include <ludi/dctl/ui/pdn.hpp>     // read
#include <ludi/dctl/variant.hpp>    // variants
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_CHECK_THROW, BOOST_REQUIRE_EQUAL
#include <format>                   // format, format_error, make_format_args, vformat
#include <stdexcept>                // invalid_argument, out_of_range

namespace {

using namespace ludi::dctl;

BOOST_AUTO_TEST_SUITE(Format)

BOOST_AUTO_TEST_CASE(AStateIsADiagramOrInANotation)
{
        auto const s = pdn::read<variants::checkers>{}("W:WK32:B1,K10");
        BOOST_CHECK_EQUAL(
                std::format("{}", s),
                "   b   .   .   .\n"
                " .   .   .   .  \n"
                "   .   B   .   .\n"
                " .   .   .   .  \n"
                "   .   .   .   .\n"
                " .   .   .   .  \n"
                "   .   .   .   .\n"
                " .   .   .   W  \n"
        );
        BOOST_CHECK_EQUAL(std::format("{:diagram}", s), std::format("{}", s));
        BOOST_CHECK_EQUAL(std::format("{:fen}", s), "W:B1,K10:WK32");
        BOOST_CHECK_EQUAL(std::format("{:hub}", s), "WbeeeeeeeeBeeeeeeeeeeeeeeeeeeeeeW");
        BOOST_CHECK_EQUAL(std::format("{:dxp}", s), "WzeeeeeeeeZeeeeeeeeeeeeeeeeeeeeeW");
}

BOOST_AUTO_TEST_CASE(AFenMayHaveRangesOfSquares)
{
        BOOST_CHECK_EQUAL(std::format("{:fen}", pdn::read<variants::frisian>{}("W:W46-50:B1-5")), "W:B1,2,3,4,5:W46,47,48,49,50");
        BOOST_CHECK_EQUAL(std::format("{:fen}", pdn::read<variants::international>{}("B:WK46-48,49:B1,3-4,K7")), "B:B1,3,4,K7:WK46,K47,K48,49");
        BOOST_CHECK(pdn::read<variants::international>{}("W:W31-50:B1-20") == initial_state<variants::international>());
        BOOST_CHECK(pdn::read<variants::checkers>{}("B:W21-32:B1-12") == initial_state<variants::checkers>());
}

BOOST_AUTO_TEST_CASE(AFenMayNameSquaresByLetterAndNumber)
{
        BOOST_CHECK(pdn::read<variants::russian>{}("W:Wa1,c1,e1,g1,b2,d2,f2,h2,a3,c3,e3,g3:Bb8,d8,f8,h8,a7,c7,e7,g7,b6,d6,f6,h6") == initial_state<variants::russian>());
        BOOST_CHECK(pdn::read<variants::russian>{}("W:BKa1,Ka3:WKb8,Kd8") == pdn::read<variants::russian>{}("W:BK29,K21:WK1,K2"));
}

BOOST_AUTO_TEST_CASE(AFenMayLeaveASideOut)
{
        auto const read = pdn::read<variants::international>{};
        BOOST_CHECK(read("W:W46:B") == read("W:W46"));
        BOOST_CHECK(read("W:W46:B.") == read("W:W46"));
        BOOST_CHECK(read("B::") == read(""));
}

BOOST_AUTO_TEST_CASE(AnythingElseIsNoFen)
{
        auto const read = pdn::read<variants::international>{};
        for (auto const* const fen : {"X", "46", "W:46", "W:W46;47", "W:W46,", "W:W46-", "W:WK", "W:W50-46", "W:W46:B1 2", "W:W46.47", "W:Wx"}) {
                BOOST_CHECK_THROW(static_cast<void>(read(fen)), std::invalid_argument);
        }
}

BOOST_AUTO_TEST_CASE(ASquareOffTheBoardIsAnError)
{
        auto const read = pdn::read<variants::international>{};
        for (auto const* const fen : {"W:W0", "W:W51", "W:W46-51", "W:Wa2", "W:Wz1"}) {
                BOOST_CHECK_THROW(static_cast<void>(read(fen)), std::out_of_range);
        }
}

BOOST_AUTO_TEST_CASE(AnActionIsInTheNotationOfItsRulesUnlessAskedOtherwise)
{
        auto const push = basic_successor<variants::international>::actions(pdn::read<variants::international>{}("W:W46"));
        BOOST_REQUIRE_EQUAL(push.size(), 1U);
        BOOST_CHECK_EQUAL(std::format("{0} {0:numeric} {0:algebraic}", push[0]), "46-41 46-41 a1-b2");

        auto const jump = basic_successor<variants::russian>::actions(pdn::read<variants::russian>{}("W:W22:B18"));
        BOOST_REQUIRE_EQUAL(jump.size(), 1U);
        BOOST_CHECK_EQUAL(std::format("{0} {0:algebraic} {0:numeric}", jump[0]), "c3:e5 c3:e5 22:15");
        BOOST_CHECK_EQUAL(std::format("{:hub}", push[0]), "46-41");
        BOOST_CHECK_EQUAL(std::format("{:hub}", jump[0]), "22x15x18");
}

BOOST_AUTO_TEST_CASE(AnyOtherSpecOfAStateIsAnError)
{
        auto const s = pdn::read<variants::international>{}("W:W46");
        for (auto const* const spec : {"{:f}", "{:fenn}", "{:pdn}"}) {
                BOOST_CHECK_THROW(static_cast<void>(std::vformat(spec, std::make_format_args(s))), std::format_error);
        }
}

BOOST_AUTO_TEST_CASE(AnyOtherSpecOfAnActionIsAnError)
{
        auto const actions = basic_successor<variants::international>::actions(pdn::read<variants::international>{}("W:W46"));
        auto const& a      = actions[0];
        for (auto const* const spec : {"{:n}", "{:numeric }", "{:dxp}"}) {
                BOOST_CHECK_THROW(static_cast<void>(std::vformat(spec, std::make_format_args(a))), std::format_error);
        }
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
