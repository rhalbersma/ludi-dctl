//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/state.hpp>       // basic_state
#include <ludi/dctl/state/color.hpp> // color
#include <ludi/dctl/ui/dxp.hpp>      // back_code, engine, gameacc, gamereq, match, message, move, read_message, starting_position, tally, write_message
#include <ludi/dctl/ui/pdn.hpp>      // read
#include <ludi/dctl/variant.hpp>     // variant, variants
#include <boost/test/unit_test.hpp>  // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_REQUIRE, BOOST_TEST_CONTEXT
#include <chrono>                    // minutes, seconds
#include <condition_variable>        // condition_variable
#include <cstddef>                   // size_t
#include <deque>                     // deque
#include <future>                    // async, launch
#include <initializer_list>          // initializer_list
#include <mutex>                     // mutex, scoped_lock, unique_lock
#include <optional>                  // nullopt, optional
#include <string>                    // string
#include <string_view>               // string_view
#include <utility>                   // move
#include <vector>                    // vector

namespace {

using namespace ludi::dctl;

constexpr auto hash_size = 1U; // MiB

// Says what the other side is to say, whatever the engine sends, and closes after that.
class script
{
        std::deque<std::string> m_lines;

public:
        static constexpr auto max_polls = 10;

        bool is_open  = false;
        int num_polls = 0;
        std::vector<std::string> sent;

        script(std::initializer_list<std::string> lines)
                : m_lines(lines)
        {}

        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                if (m_lines.empty()) {
                        return std::nullopt;
                }
                auto text = std::move(m_lines.front());
                m_lines.pop_front();
                return text;
        }

        // While open, it has an answer only once it was asked so many times.
        [[nodiscard]] auto poll()
                -> std::optional<std::string>
        {
                ++num_polls;
                return is_open and num_polls >= max_polls ? receive() : std::nullopt;
        }

        // There will be nothing but what it has, which it need not say.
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

// The one end of a line between two threads.
class pipe
{
        std::mutex m_mutex;
        std::condition_variable m_has_news;
        std::deque<std::string> m_lines;
        bool m_is_closed = false;

        [[nodiscard]] auto pop()
                -> std::optional<std::string>
        {
                if (m_lines.empty()) {
                        return std::nullopt;
                }
                auto text = std::move(m_lines.front());
                m_lines.pop_front();
                return text;
        }

public:
        pipe* other = nullptr;

        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                auto lock = std::unique_lock(m_mutex);
                m_has_news.wait(lock, [this] -> bool { return m_is_closed or not m_lines.empty(); });
                return pop();
        }

        [[nodiscard]] auto poll()
                -> std::optional<std::string>
        {
                auto const lock = std::scoped_lock(m_mutex);
                return pop();
        }

        [[nodiscard]] auto is_closed()
                -> bool
        {
                auto const lock = std::scoped_lock(m_mutex);
                return m_is_closed and m_lines.empty();
        }

        void push(std::string_view text)
        {
                auto const lock = std::scoped_lock(m_mutex);
                m_lines.emplace_back(text);
                m_has_news.notify_one();
        }

        void close()
        {
                auto const lock = std::scoped_lock(m_mutex);
                m_is_closed     = true;
                m_has_news.notify_one();
        }

        void send(std::string_view text) const
        {
                other->push(text);
        }
};

void ignore(std::string_view)
{}

// What a follower of a variant has to say to a script, and how it counts the games.
template<variant const& V>
struct followed
{
        script connection;
        dxp::tally tally;

        followed(std::initializer_list<std::string> lines)
                : connection(lines)
        {
                auto e = dxp::engine<V, script>(&connection, "Ludi", hash_size, ignore); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                tally  = e.follow();
        }
};

using international = followed<variants::international>;

// A request to play from a position of at most a minute for each player, which has the squares that are not empty.
[[nodiscard]] auto request(dxp::color follower, dxp::color first, std::initializer_list<std::pair<std::size_t, char>> pieces, int number_of_moves = 0)
        -> std::string
{
        auto position = std::string(50, 'e'); // NOLINT(readability-magic-numbers): the squares of the board
        for (auto const& [sq, piece] : pieces) {
                position.at(sq - 1) = piece;
        }
        return dxp::write_message(dxp::gamereq{
                .initiator_name      = "Test",
                .follower_color      = follower,
                .thinking_time       = std::chrono::minutes(1),
                .number_of_moves     = number_of_moves,
                .start               = dxp::starting_position::given,
                .color_to_move_first = first,
                .position            = position,
        });
}

auto const accepted = dxp::write_message(dxp::gameacc{.follower_name = "Ludi"}); // NOLINT(cert-err58-cpp, bugprone-throwing-static-initialization)

BOOST_AUTO_TEST_SUITE(DamExchange)

// http://www.mesander.nl/damexchange/edxplg2.htm
BOOST_AUTO_TEST_CASE(TheExamplesOfTheProtocolComeBackAsTheyWere)
{
        for (auto const* const text : {
                     "R01Tornado voor Windows 4.0        W060065A",
                     "ATornado voor Windows 4.0        0",
                     "M0012061100",
                     "M001205250422122320",
                     "E00",
                     "CWhat do you think about move 35?",
                     "B005Z",
                     "K1",
             }) {
                BOOST_TEST_CONTEXT(text)
                {
                        auto const m = dxp::read_message(text);
                        BOOST_CHECK(m.has_value());
                        BOOST_CHECK_EQUAL(m ? dxp::write_message(*m) : "", text);
                }
        }
}

BOOST_AUTO_TEST_CASE(AMessageHasItsFields)
{
        using dxp::read_message;
        BOOST_CHECK(read_message("R01Tornado voor Windows 4.0        Z060065A") == dxp::message(dxp::gamereq{.initiator_name = "Tornado voor Windows 4.0", .follower_color = dxp::color::black, .thinking_time = std::chrono::minutes(60), .number_of_moves = 65}));
        BOOST_CHECK(read_message("M001205250422122320") == dxp::message(dxp::move{.time = std::chrono::seconds(12), .from_field = 5, .to_field = 25, .captured_pieces = {22, 12, 23, 20}}));
        BOOST_CHECK(read_message("E21") == dxp::message(dxp::gameend{.reason = dxp::reason_code::draw, .stop = dxp::stop_code::stop}));
        BOOST_CHECK(read_message("B005Z") == dxp::message(dxp::backreq{.move_number = 5, .color_to_move = dxp::color::black}));
        BOOST_CHECK(read_message("K2") == dxp::message(dxp::backacc{.acceptance = dxp::back_code::declined}));

        // A later version may look like anything.
        BOOST_CHECK(read_message("R02 something else") == dxp::message(dxp::gamereq{.version = 2}));
}

BOOST_AUTO_TEST_CASE(WhatIsNoMessageIsNotRead)
{
        for (auto const* const text : {
                     "", "This is no message", "R", "R01", "R0x", "R01Tornado voor Windows 4.0        X060065A", "R01Tornado voor Windows 4.0        W060065C",
                     "R01Tornado voor Windows 4.0        W060065AB", "R01Tornado voor Windows 4.0        W060065B", "ATornado0", "ATornado voor Windows 4.0        4",
                     "M", "M  12 6+1 0", "M00120611", "M0012061101", "M001206110012", "M-012061100", "E0", "E40", "E02", "E00junk", "B05Z", "B005", "B005z", "K", "K3"
             }) {
                BOOST_TEST_CONTEXT(text)
                {
                        BOOST_CHECK(not dxp::read_message(text));
                }
        }
}

BOOST_AUTO_TEST_CASE(WhatDoesNotFitIsCutOff)
{
        using dxp::write_message;
        BOOST_CHECK_EQUAL(write_message(dxp::gameacc{.follower_name = std::string(40, 'x')}), "A" + std::string(32, 'x') + "0");
        BOOST_CHECK_EQUAL(write_message(dxp::gameacc{.follower_name = "Ludi"}), "ALudi" + std::string(28, ' ') + "0");
        BOOST_CHECK_EQUAL(write_message(dxp::move{.time = std::chrono::seconds(12'345), .from_field = 6, .to_field = 11}), "M9999061100");
        BOOST_CHECK_EQUAL(write_message(dxp::chat{.text = std::string(200, 'x')}).size(), dxp::max_size);
        BOOST_CHECK_EQUAL(write_message(dxp::chat{.text = std::string("a\0b\xE9", 4)}), "Ca?b?");
}

BOOST_AUTO_TEST_CASE(AFollowerAnswersARequest)
{
        // It has the first move, and there is nobody to answer it.
        auto const plays = international({request(dxp::color::white, dxp::color::white, {{47, 'W'}, {6, 'z'}}, 75)});
        BOOST_REQUIRE(plays.connection.sent.size() == 2);
        BOOST_CHECK_EQUAL(plays.connection.sent[0], accepted);
        BOOST_CHECK(plays.connection.sent[1].starts_with("M000047"));
        BOOST_CHECK(plays.tally == dxp::tally{.unfinished = 1});

        auto const answers = [](std::string const& text) -> std::string {
                auto const f = international({text});
                return f.connection.sent.empty() ? "" : f.connection.sent[0].substr(dxp::name_size + 1);
        };
        BOOST_CHECK_EQUAL(answers("R02 something else"), "1");
        BOOST_CHECK_EQUAL(answers(request(dxp::color::white, dxp::color::white, {{1, 'w'}, {6, 'z'}})), "2"); // a pawn that would be a king
        BOOST_CHECK_EQUAL(answers(request(dxp::color::white, dxp::color::white, {{6, 'z'}})), "2");           // which is over already
        BOOST_CHECK_EQUAL(answers(request(dxp::color::black, dxp::color::white, {{47, 'W'}, {6, 'z'}})), "0");
}

BOOST_AUTO_TEST_CASE(TheOneToMoveSaysHowTheGameEnded)
{
        // The initiator captures the last piece of the follower, which gives up.
        auto const loses = international({request(dxp::color::black, dxp::color::white, {{28, 'w'}, {22, 'z'}}), "M000028170122", "E00", "E01"});
        BOOST_CHECK(loses.connection.sent == (std::vector<std::string>{accepted, "E10"}));
        BOOST_CHECK(loses.tally == dxp::tally{.losses = 1});

        // The follower does so, and the initiator gives up.
        auto const wins = international({request(dxp::color::white, dxp::color::white, {{28, 'w'}, {22, 'z'}}), "E11"});
        BOOST_CHECK(wins.connection.sent == (std::vector<std::string>{accepted, "M000028170122", "E01"}));
        BOOST_CHECK(wins.tally == dxp::tally{.wins = 1});

        // What is certain does not depend on what the other side says.
        auto const claims = international({request(dxp::color::white, dxp::color::white, {{28, 'w'}, {22, 'z'}}), "E31"});
        BOOST_CHECK(claims.tally == dxp::tally{.wins = 1});

        // In breakthrough the first king wins.
        auto const breaks = followed<variants::breakthrough>({request(dxp::color::black, dxp::color::white, {{7, 'w'}, {20, 'z'}}), "M00000701"
                                                                                                                                    "00",
                                                              "E01"});
        BOOST_CHECK(breaks.connection.sent == (std::vector<std::string>{accepted, "E10"}));
}

BOOST_AUTO_TEST_CASE(AGameEndsAfterItsNumberOfMoves)
{
        auto const f = international({request(dxp::color::black, dxp::color::black, {{47, 'w'}, {4, 'z'}}, 1), "M0000474100", "E00"});
        BOOST_REQUIRE(f.connection.sent.size() == 3);
        BOOST_CHECK_EQUAL(f.connection.sent[2], "E00");
        BOOST_CHECK(f.tally == dxp::tally{.unfinished = 1});
}

BOOST_AUTO_TEST_CASE(AnIllegalMoveEndsTheGame)
{
        for (auto const* const text : {"M0000283300", "M0000282300", "M000028170123", "M0000009900", "junk"}) {
                BOOST_TEST_CONTEXT(text)
                {
                        auto const f = international({request(dxp::color::black, dxp::color::white, {{28, 'w'}, {22, 'z'}}), text, "E00"});
                        BOOST_REQUIRE(f.connection.sent.size() == 3);
                        BOOST_CHECK(f.connection.sent[1].starts_with("Cillegal move: "));
                        BOOST_CHECK_EQUAL(f.connection.sent[2], "E00");
                        BOOST_CHECK(f.tally == dxp::tally{.unfinished = 1});
                }
        }
}

BOOST_AUTO_TEST_CASE(AFollowerGoesBack)
{
        // Black has a pawn with one way to go. Both sides move, after which white goes back to its own first move, and has another.
        auto const start = request(dxp::color::black, dxp::color::white, {{47, 'w'}, {5, 'z'}});
        auto const back  = international({start, "M0000474100", "B001W", "M0000474200", "Cwell", "E11"});
        BOOST_CHECK(back.connection.sent == (std::vector<std::string>{accepted, "M0000051000", "K0", "M0000051000", "E01"}));
        BOOST_CHECK(back.tally == dxp::tally{.wins = 1});

        // There is no such move yet.
        auto const ahead = international({start, "B001Z", "M0000474200"});
        BOOST_CHECK(ahead.connection.sent == (std::vector<std::string>{accepted, "K2", "M0000051000"}));

        // Where black starts, its first move is number 1, and that of white after it number 2.
        auto const black = international({request(dxp::color::white, dxp::color::black, {{46, 'w'}, {5, 'z'}}), "M0000051000", "B001Z", "M0000051000"});
        BOOST_CHECK(black.connection.sent == (std::vector<std::string>{accepted, "M0000464100", "K0", "M0000464100"}));
}

BOOST_AUTO_TEST_CASE(AnEnginePondersUntilThereIsAMessage)
{
        for (auto const can_ponder : {true, false}) {
                auto connection    = script({dxp::write_message(dxp::gamereq{.initiator_name = "Test", .follower_color = dxp::color::black, .thinking_time = std::chrono::minutes(0)}), "E01"});
                connection.is_open = true;
                auto e             = dxp::engine<variants::international, script>(&connection, "Ludi", hash_size, ignore, can_ponder);
                BOOST_CHECK(e.follow() == dxp::tally{.unfinished = 1});
                BOOST_CHECK_EQUAL(connection.num_polls, can_ponder ? script::max_polls : 0);
        }
}

BOOST_AUTO_TEST_CASE(AnInitiatorAsksForItsGames)
{
        using state_type = basic_state<variants::international>;

        auto const initiate = [](std::initializer_list<std::string> lines, dxp::match<state_type> const& games) -> std::pair<std::vector<std::string>, dxp::tally> {
                auto connection = script(lines);
                auto e          = dxp::engine<variants::international, script>(&connection, "Ludi", hash_size, ignore);
                auto const sum  = e.initiate(games);
                return {connection.sent, sum};
        };
        auto const name = "Ludi" + std::string(28, ' ');

        // Black has the first game, so the follower opens it. The second one is the last, which the initiator says as it ends.
        auto const [sent, sum] = initiate({accepted, "E00", accepted, "E00"}, {.num_games = 2, .time = std::chrono::minutes::zero(), .num_actions = 1, .side = color::black});
        BOOST_REQUIRE(sent.size() == 5);
        BOOST_CHECK_EQUAL(sent[0], "R01" + name + "W000001A");
        BOOST_CHECK_EQUAL(sent[1], "E00");
        BOOST_CHECK_EQUAL(sent[2], "R01" + name + "Z000001A");
        BOOST_CHECK(sent[3].starts_with("M"));
        BOOST_CHECK_EQUAL(sent[4], "E01");
        BOOST_CHECK(sum == dxp::tally{.unfinished = 2});

        // The follower may refuse one game, or all.
        auto const refused = "A" + name;
        BOOST_CHECK_EQUAL(initiate({refused + "2", refused + "2"}, {.num_games = 2}).first.size(), 2UZ);
        BOOST_CHECK_EQUAL(initiate({refused + "3", refused + "3"}, {.num_games = 2}).first.size(), 1UZ);
        BOOST_CHECK_EQUAL(initiate({refused + "1", refused + "1"}, {.num_games = 2}).first.size(), 1UZ);

        // An opening is for two games.
        auto const opening = pdn::read<variants::international>()("B:W47:B5");
        auto const asked   = initiate({refused + "2", refused + "2"}, {.num_games = 2, .openings = {opening}}).first;
        BOOST_REQUIRE(asked.size() == 2);
        BOOST_CHECK_EQUAL(asked[0], "R01" + name + "Z003075BZeeeez" + std::string(41, 'e') + "weee");
        BOOST_CHECK_EQUAL(asked[1], "R01" + name + "W003075BZeeeez" + std::string(41, 'e') + "weee");
}

// An initiator and a follower that play a match.
template<variant const& V>
[[nodiscard]] auto play_match(dxp::match<basic_state<V>> const& games) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        -> std::pair<dxp::tally, dxp::tally>
{
        auto a  = pipe();
        auto b  = pipe();
        a.other = &b;
        b.other = &a;

        auto follower        = std::async(std::launch::async, [&] -> dxp::tally {
                auto e         = dxp::engine<V, pipe>(&b, "Follower", hash_size, ignore); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                auto const sum = e.follow();
                a.close();
                return sum;
        });
        auto e               = dxp::engine<V, pipe>(&a, "Initiator", hash_size, ignore); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        auto const initiated = e.initiate(games);
        b.close();
        return {initiated, follower.get()};
}

BOOST_AUTO_TEST_CASE(BothSidesAgreeOnAMatch)
{
        auto const check = []<variant const & V>(std::string_view fen) -> void {
                auto const [a, b] = play_match<V>({.num_games = 4, .time = std::chrono::minutes::zero(), .num_actions = 0, .openings = {pdn::read<V>()(fen)}});
                BOOST_CHECK_EQUAL(a.wins + a.draws + a.losses, 4);
                BOOST_CHECK_EQUAL(a.unfinished, 0);
                BOOST_CHECK(b == (dxp::tally{.wins = a.losses, .draws = a.draws, .losses = a.wins}));
        };
        check.template operator()<variants::international>("W:W31-40:B11-20");
        check.template operator()<variants::killer>("W:W31-40:B11-20");
        check.template operator()<variants::frisian>("W:W31-40:B11-20");
        check.template operator()<variants::giveaway>("W:W31-40:B11-20");
        check.template operator()<variants::breakthrough>("W:W31-40:B11-20");
        check.template operator()<variants::checkers>("B:W21-32:B1-12");
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
