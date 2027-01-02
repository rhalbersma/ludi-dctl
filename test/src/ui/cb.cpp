//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/rules.hpp>      // rule
#include <ludi/dctl/state.hpp>      // initial_state
#include <ludi/dctl/transition.hpp> // successor
#include <ludi/dctl/ui/cb.hpp>      // board, coor, engine, game, games, list_moves, move, moves, position, read_fen, renumber, reply_size, result, time_for_move, to_coor, to_number, to_position, to_state, write_moves
#include <ludi/dctl/variant.hpp>    // variants
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_CASE_TEMPLATE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_REQUIRE, BOOST_TEST_CONTEXT
#include <algorithm>                // contains, equal
#include <array>                    // array
#include <chrono>                   // milliseconds
#include <cstddef>                  // size_t
#include <cstdlib>                  // abs
#include <optional>                 // nullopt
#include <random>                   // mt19937
#include <ranges>                   // iota
#include <set>                      // set
#include <stop_token>               // stop_source
#include <string>                   // string
#include <string_view>              // string_view
#include <tuple>                    // tuple
#include <type_traits>              // type_identity
#include <vector>                   // vector

namespace {

using namespace ludi::dctl;

using all_games = std::tuple<
        cb::games::checkers, cb::games::suicide, cb::games::kingscourt, cb::games::italian, cb::games::pool,
        cb::games::spanish, cb::games::russian, cb::games::russian_giveaway, cb::games::brazilian, cb::games::czech, cb::games::thai>;

[[nodiscard]] auto at(cb::board& b, cb::coor c)
        -> int&
{
        return b.at(static_cast<std::size_t>(c.x)).at(static_cast<std::size_t>(c.y));
}

// The number that CheckerBoard has for a square.
template<cb::game G>
[[nodiscard]] auto number(cb::coor c)
        -> int
{
        return cb::renumber(G::type, cb::to_number(G::variant.board, c));
}

// What CheckerBoard makes of a move, which it knows nothing else about.
[[nodiscard]] auto made(cb::board b, cb::move const& m)
        -> cb::board
{
        BOOST_CHECK_EQUAL(at(b, m.from), m.oldpiece);
        at(b, m.from) = cb::nothing;
        for (auto const i : std::views::iota(0UZ, static_cast<std::size_t>(m.jumps))) {
                BOOST_CHECK_EQUAL(at(b, m.del.at(i)), m.delpiece.at(i));
                at(b, m.del.at(i)) = cb::nothing;
        }
        BOOST_CHECK_EQUAL(at(b, m.to), cb::nothing);
        at(b, m.to) = m.newpiece;
        return b;
}

// Whether each jump goes along a diagonal, over the piece that it captures and no other square that is not empty.
[[nodiscard]] auto is_connected(cb::board b, cb::move const& m)
        -> bool
{
        auto from   = m.from;
        at(b, from) = cb::nothing;
        for (auto const i : std::views::iota(0UZ, static_cast<std::size_t>(m.jumps))) {
                auto const dest = m.path.at(i + 1);
                auto const dx   = dest.x > from.x ? 1 : -1;
                auto const dy   = dest.y > from.y ? 1 : -1;
                if (std::abs(dest.x - from.x) != std::abs(dest.y - from.y) or dest == from) {
                        return false;
                }
                auto num_captured = 0;
                for (auto c = cb::coor{.x = from.x + dx, .y = from.y + dy}; c != dest; c = {.x = c.x + dx, .y = c.y + dy}) {
                        if (c == m.del.at(i)) {
                                ++num_captured;
                        } else if (at(b, c) != cb::nothing) {
                                return false;
                        }
                }
                if (num_captured != 1 or at(b, dest) != cb::nothing) {
                        return false;
                }
                from = dest;
        }
        return m.jumps == 0 or from == m.to;
}

template<class Engine>
[[nodiscard]] auto ask(Engine& e, std::string_view command)
        -> std::string
{
        auto reply       = std::array<char, cb::reply_size>();
        auto const knows = e.command(command, reply);
        BOOST_CHECK_EQUAL(knows, std::string_view(reply.data()) != "?");
        return reply.data();
}

BOOST_AUTO_TEST_SUITE(CheckerBoard)

BOOST_AUTO_TEST_CASE(SquaresHaveTheNumbersOfCheckerBoard)
{
        // Both corners of black, a square of the next row, and the corner of white, in the numbers of cb_interface.h.
        constexpr auto last    = static_cast<int>(cb::board_size) - 1;
        auto const has_numbers = []<cb::game G>(std::type_identity<G>, std::array<int, 4> const& expected) -> bool {
                auto const corners = std::array{cb::coor{.x = 0, .y = 0}, cb::coor{.x = last - 1, .y = 0}, cb::coor{.x = 1, .y = 1}, cb::coor{.x = last, .y = last}};
                return std::ranges::equal(corners, expected, {}, number<G>);
        };
        BOOST_CHECK(has_numbers(std::type_identity<cb::games::checkers>(), {4, 1, 8, 29}));
        BOOST_CHECK(has_numbers(std::type_identity<cb::games::italian>(), {1, 4, 5, 32}));
        BOOST_CHECK(has_numbers(std::type_identity<cb::games::spanish>(), {32, 29, 28, 1}));
        BOOST_CHECK(has_numbers(std::type_identity<cb::games::czech>(), {32, 29, 28, 1}));
}

BOOST_AUTO_TEST_CASE_TEMPLATE(NumbersAndCoordinatesGoBothWays, G, all_games)
{
        auto seen = std::set<int>();
        for (auto n = 1; n <= cb::num_squares; ++n) {
                auto const c = cb::to_coor(G::variant.board, n);
                BOOST_CHECK_EQUAL((c.x + c.y) % 2, 0);
                BOOST_CHECK_EQUAL(cb::to_number(G::variant.board, c), n);
                BOOST_CHECK_EQUAL(cb::renumber(G::type, cb::renumber(G::type, n)), n);
                seen.insert(cb::renumber(G::type, n));
        }
        BOOST_CHECK_EQUAL(static_cast<int>(seen.size()), cb::num_squares);
        BOOST_CHECK_EQUAL(*seen.begin(), 1);
        BOOST_CHECK_EQUAL(*seen.rbegin(), cb::num_squares);
}

// The examples of the API reference.
BOOST_AUTO_TEST_CASE(ListsTheMovesOfTheReference)
{
        BOOST_CHECK_EQUAL(cb::list_moves<cb::games::italian>("B:W31:B3").value_or(""), "movelist 2,0,6,6,3,6;0,6,6,3,7;");
        BOOST_CHECK_EQUAL(cb::list_moves<cb::games::italian>("B:W11,13,19,21:B6,9").value_or(""), "movelist 2,2,6,6,9,25,18,13,5,25,21,5;2,6,6,6,22,15,11,5,22,19,5;");
}

BOOST_AUTO_TEST_CASE_TEMPLATE(AnswersTheQuestionThatCheckerBoardStartsWith, G, all_games)
{
        BOOST_CHECK_EQUAL(cb::list_moves<G>("B:W1:B").value_or(""), "movelist 0");
}

BOOST_AUTO_TEST_CASE(HasNoMovesForWhatIsNoPosition)
{
        for (auto const* const fen : {"", "X:W21:B1", "B:W33:B1", "B:W0:B1", "B:Q21:B1", "B:W21:B1:", "B:W21:B1 x", "B:W1:B12"}) {
                BOOST_TEST_CONTEXT(fen)
                {
                        BOOST_CHECK(not cb::list_moves<cb::games::checkers>(fen));
                }
        }
}

// A route goes where another one does in some of these, and there is no room for them all.
BOOST_AUTO_TEST_CASE(ListsAnActionOnceWhereNotEveryRouteFits)
{
        using G = cb::games::russian;

        constexpr auto fen = std::string_view("W:WK23,K31:B6,7,10,17,18,19,26,27");

        auto const p   = cb::read_fen<G>(fen);
        auto const s   = p ? cb::to_state<G>(*p) : std::nullopt;
        auto const all = s ? cb::moves<G>(*s) : std::vector<cb::move>();
        BOOST_CHECK_EQUAL(all.size(), 24UZ);
        BOOST_CHECK(not cb::write_moves<G>(all));
        BOOST_CHECK(cb::list_moves<G>(fen).value_or("").starts_with("movelist 19,"));
}

// Whether what CheckerBoard makes of the moves from a state is what the actions lead to.
template<cb::game G>
[[nodiscard]] auto lead_to_the_same(auto const& s, auto const& actions)
        -> bool
{
        using transition = successor<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        auto expected = std::set<cb::board>();
        for (auto const& a : actions) {
                expected.insert(cb::to_position<G>(transition::result(s, a)).squares);
        }
        auto const squares = cb::to_position<G>(s).squares;
        auto found         = std::set<cb::board>();
        for (auto const& m : cb::moves<G>(s)) {
                found.insert(made(squares, m));
                // Where a piece goes as it is captured, a later jump may pass its square.
                BOOST_CHECK(contains(G::variant.rules.flags, rule::passing_capture) or is_connected(squares, m));
        }
        return found == expected;
}

BOOST_AUTO_TEST_CASE_TEMPLATE(MovesLeadToTheStatesOfTheActions, G, all_games)
{
        using transition = successor<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        constexpr auto num_games  = 200;
        constexpr auto max_length = 200;

        auto generator = std::mt19937(); // NOLINT(cert-msc32-c, cert-msc51-cpp, bugprone-random-generator-seed): the same games each time
        for (auto i = 0; i < num_games; ++i) {
                auto s = initial_state<G::variant>(); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                for (auto j = 0; j < max_length; ++j) {
                        BOOST_REQUIRE(cb::to_state<G>(cb::to_position<G>(s)) == s);
                        auto const actions = transition::actions(s);
                        BOOST_REQUIRE(lead_to_the_same<G>(s, actions));
                        if (actions.empty()) {
                                break;
                        }
                        s = transition::result(s, actions[generator() % actions.size()]);
                }
        }
}

BOOST_AUTO_TEST_CASE_TEMPLATE(StartsWhereCheckerBoardDoes, G, all_games)
{
        auto e = cb::engine<G>();
        BOOST_CHECK_EQUAL(ask(e, "get protocolversion"), "2");
        BOOST_CHECK_EQUAL(ask(e, "get gametype"), std::to_string(static_cast<int>(G::type)));

        auto const p = cb::to_position<G>(initial_state<G::variant>()); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        BOOST_CHECK_EQUAL(p.squares[0][0], cb::piece_of(cb::black, cb::man));
        BOOST_CHECK_EQUAL(p.squares[7][7], cb::piece_of(cb::white, cb::man));
        BOOST_CHECK_EQUAL(p.squares[1][0], cb::nothing);
}

BOOST_AUTO_TEST_CASE(KnowsItsCommands)
{
        auto e = cb::engine<cb::games::italian>();
        BOOST_CHECK_EQUAL(ask(e, "name"), "Ludi italian 0.1.0");
        BOOST_CHECK(ask(e, "about").starts_with("Ludi italian"));
        BOOST_CHECK_EQUAL(ask(e, "get gametype"), "22");
        BOOST_CHECK_EQUAL(ask(e, "get movelist B:W31:B3"), "movelist 2,0,6,6,3,6;0,6,6,3,7;");
        BOOST_CHECK_EQUAL(ask(e, "get hashsize"), "64");
        BOOST_CHECK_EQUAL(ask(e, "set hashsize 8"), "hashsize set to 8");
        BOOST_CHECK_EQUAL(ask(e, "get hashsize"), "8");
        BOOST_CHECK_EQUAL(ask(e, "set hashsize 0"), "hashsize set to 1");
        BOOST_CHECK_EQUAL(ask(e, "set hashsize x"), "?");
        BOOST_CHECK_EQUAL(ask(e, "get ponder"), "1");
        BOOST_CHECK_EQUAL(ask(e, "set ponder 0"), "ponder set to 0");
        BOOST_CHECK_EQUAL(ask(e, "get ponder"), "0");
        BOOST_CHECK_EQUAL(ask(e, "set ponder x"), "?");
        BOOST_CHECK_EQUAL(ask(e, "set gamehist B:WK32:BK1"), "gamehist set");
        BOOST_CHECK_EQUAL(ask(e, "set gamehist B:WK32:BK1 1-5 32-28"), "gamehist set");
        BOOST_CHECK_EQUAL(ask(e, "set gamehist B:WK32:BK1 1-9"), "?");
        BOOST_CHECK_EQUAL(ask(e, "set gamehist B:WK32:BK1 1"), "?");
        for (auto const* const command : {"", "get", "set", "get book", "set book 1", "help", "nonsense"}) {
                BOOST_CHECK_EQUAL(ask(e, command), "?");
        }

        // A reply never outgrows its buffer.
        auto small = std::array{'a', 'b', 'c', 'd'};
        BOOST_CHECK(e.command("name", small));
        BOOST_CHECK_EQUAL(small.data(), "Lud");
}

BOOST_AUTO_TEST_CASE(ReadsTheTimeForAMove)
{
        using std::chrono::milliseconds;
        constexpr auto seconds = 2.5;
        constexpr auto half    = 0x1'0000; // of an int
        BOOST_CHECK(cb::time_for_move(seconds, 0, 0) == milliseconds(2'500));
        BOOST_CHECK(cb::time_for_move(seconds, 2, 0) == milliseconds(2'500));
        BOOST_CHECK(cb::time_for_move(-1, 0, 0) == milliseconds(0));

        // Sixty seconds are left, and one is added for each move, in each of the units.
        auto const packed = [](int left, int increment) -> int { return (left * half) + increment; };
        BOOST_CHECK(cb::time_for_move(9, 1 << 2, packed(60'000 / 2, 1'000)) == milliseconds((30'000 + (29 * 1'000)) / 30));
        BOOST_CHECK(cb::time_for_move(9, 2 << 2, packed(6'000, 100)) == milliseconds((60'000 + (29 * 1'000)) / 30));
        BOOST_CHECK(cb::time_for_move(9, 3 << 2, packed(600, 10)) == milliseconds((60'000 + (29 * 1'000)) / 30));
        // A clock with its upper bit set is not below zero.
        BOOST_CHECK(cb::time_for_move(9, 2 << 2, static_cast<int>(0xFFFF0000U)) == milliseconds(655'350 / 30));
}

// Has an engine make a move, and checks that it is one of the state.
template<cb::game G>
void check_move(cb::engine<G>& e, cb::position& p, std::vector<cb::move> const& all)
{
        constexpr auto seconds = 0.01;

        auto const before = p;
        auto status       = std::array<char, cb::reply_size>();
        auto play_now     = 0;
        auto m            = cb::move();
        static_cast<void>(e.get_move(p.squares, p.to_move, seconds, status, play_now, 0, 0, m));
        BOOST_CHECK(std::ranges::contains(all, m));
        BOOST_CHECK(made(before.squares, m) == p.squares);
        BOOST_CHECK(std::string_view(status.data()).starts_with("depth "));

        auto same = cb::move();
        BOOST_CHECK(e.is_legal(before.squares, before.to_move, number<G>(m.from), number<G>(m.to), same));
        BOOST_CHECK(same.from == m.from and same.to == m.to);
        BOOST_CHECK(not e.is_legal(before.squares, before.to_move, number<G>(m.from), number<G>(m.from), same));
        p.to_move = p.to_move == cb::black ? cb::white : cb::black;
}

BOOST_AUTO_TEST_CASE_TEMPLATE(MakesItsMoveOnTheBoard, G, all_games)
{
        constexpr auto num_moves = 20;

        auto e = cb::engine<G>();
        BOOST_CHECK_EQUAL(ask(e, "set hashsize 1"), "hashsize set to 1");
        auto p = cb::to_position<G>(initial_state<G::variant>()); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        for (auto i = 0; i < num_moves; ++i) {
                auto const s = cb::to_state<G>(p);
                BOOST_REQUIRE(s.has_value());
                auto const all = s ? cb::moves<G>(*s) : std::vector<cb::move>();
                if (all.empty()) {
                        break;
                }
                check_move(e, p, all);
        }
}

// The result of a search that starts from a position, for the side to move.
template<cb::game G>
[[nodiscard]] auto result_of(std::string_view fen, std::string_view history = "")
        -> cb::result
{
        constexpr auto seconds = 0.2;

        auto e = cb::engine<G>();
        static_cast<void>(ask(e, "set hashsize 1"));
        if (not history.empty()) {
                BOOST_CHECK_EQUAL(ask(e, "set gamehist " + std::string(history)), "gamehist set");
        }
        auto p        = cb::read_fen<G>(fen).value_or(cb::position());
        auto status   = std::array<char, cb::reply_size>();
        auto play_now = 0;
        auto m        = cb::move();
        return e.get_move(p.squares, p.to_move, seconds, status, play_now, 0, 0, m);
}

BOOST_AUTO_TEST_CASE(ClaimsWhatIsCertain)
{
        // Black captures the last piece, which in suicide loses.
        BOOST_CHECK(result_of<cb::games::checkers>("B:W6:B1") == cb::result::win);
        BOOST_CHECK(result_of<cb::games::suicide>("B:W6:B1") == cb::result::loss);
        // No moves are left.
        BOOST_CHECK(result_of<cb::games::checkers>("B:W5,6,9,10:B1") == cb::result::loss);
        BOOST_CHECK(result_of<cb::games::suicide>("B:W5,6,9,10:B1") == cb::result::win);
        // Black gets the first king.
        BOOST_CHECK(result_of<cb::games::kingscourt>("B:W12:B25") == cb::result::win);
        BOOST_CHECK(result_of<cb::games::checkers>("B:W21,22,23:B1,2,3") == cb::result::unknown);
}

BOOST_AUTO_TEST_CASE(ClaimsADrawByRepetition)
{
        // Black has one move from the corner, to where it has been twice in the first of these games, and once in the second.
        constexpr auto fen = std::string_view("B:WK29:BK4");
        BOOST_CHECK(result_of<cb::games::checkers>(fen, "B:WK25:BK8 8-4 25-29 4-8 29-25 8-4 25-29 4-8 29-25 8-4 25-29") == cb::result::draw);
        BOOST_CHECK(result_of<cb::games::checkers>(fen, "B:WK25:BK8 8-4 25-29 4-8 29-25 8-4 25-29") == cb::result::unknown);
        // The history of another position does not count.
        BOOST_CHECK(result_of<cb::games::checkers>(fen, "B:WK25:BK8 8-4 25-29 4-8 29-25 8-4 25-29 4-8 29-25") == cb::result::unknown);
}

BOOST_AUTO_TEST_CASE(StopsAtOnceWhenToldToPlay)
{
        auto e        = cb::engine<cb::games::russian>();
        auto p        = cb::to_position<cb::games::russian>(initial_state<variants::russian>());
        auto status   = std::array<char, cb::reply_size>();
        auto play_now = 1;
        auto m        = cb::move();
        static_cast<void>(ask(e, "set hashsize 1"));
        BOOST_CHECK(e.get_move(p.squares, p.to_move, 1'000, status, play_now, 0, 0, m) == cb::result::unknown);
        BOOST_CHECK_EQUAL(m.oldpiece, cb::piece_of(cb::white, cb::man));
}

// Whether an engine ponders after its answer to a position.
template<cb::game G>
[[nodiscard]] auto ponders(std::string_view fen, std::string_view command)
        -> bool
{
        constexpr auto time = std::chrono::milliseconds(1);

        auto e = cb::engine<G>();
        static_cast<void>(ask(e, "set hashsize 1"));
        BOOST_CHECK_EQUAL(ask(e, command), std::string(command).insert(command.rfind(' '), " set to").substr(4));
        auto const ending = std::stop_source();
        BOOST_CHECK(not e.ponder(ending.get_token(), time)); // before any search

        auto p        = cb::read_fen<G>(fen).value_or(cb::position());
        auto status   = std::array<char, cb::reply_size>();
        auto play_now = 0;
        auto m        = cb::move();
        static_cast<void>(e.get_move(p.squares, p.to_move, 0.01, status, play_now, 0, 0, m)); // NOLINT(readability-magic-numbers): seconds
        auto const result = e.ponder(ending.get_token(), time);
        BOOST_CHECK(not e.ponder(ending.get_token(), time)); // only once

        // One that was told to stop before it began does nothing.
        static_cast<void>(e.get_move(p.squares, p.to_move, 0.01, status, play_now, 0, 0, m)); // NOLINT(readability-magic-numbers): seconds
        std::stop_source(ending).request_stop();                                              // which shares its state, as the one here is const
        BOOST_CHECK(not e.ponder(ending.get_token(), time));
        return result;
}

BOOST_AUTO_TEST_CASE(PondersWhatIsNotCertain)
{
        using cb::games::checkers;

        constexpr auto start = std::string_view("B:W21,22,23,24,25,26,27,28,29,30,31,32:B1,2,3,4,5,6,7,8,9,10,11,12");
        BOOST_CHECK(ponders<checkers>(start, "set ponder 1"));
        BOOST_CHECK(not ponders<checkers>(start, "set ponder 0"));
        BOOST_CHECK(not ponders<checkers>("W:W18:B14", "set ponder 1")); // a win
}

BOOST_AUTO_TEST_CASE(LeavesWhatIsNoPositionAsItIs)
{
        auto e            = cb::engine<cb::games::checkers>();
        auto squares      = cb::board();
        squares[0][0]     = cb::piece_of(cb::white, cb::man); // which would be a king there
        squares[1][1]     = cb::piece_of(cb::black, cb::man);
        auto const before = squares;
        auto status       = std::array<char, cb::reply_size>();
        auto play_now     = 0;
        auto m            = cb::move();
        BOOST_CHECK(e.get_move(squares, cb::black, 1, status, play_now, 0, 0, m) == cb::result::unknown);
        BOOST_CHECK(squares == before);
        BOOST_CHECK(e.get_move(squares, 3, 1, status, play_now, 0, 0, m) == cb::result::unknown);
        BOOST_CHECK(not e.is_legal(squares, cb::black, 8, 11, m));
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
