//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/dxp.hpp>     // null_modem
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_CHECK_LT, BOOST_TEST_CONTEXT
#include <algorithm>                // equal
#include <chrono>                   // hours, milliseconds, minutes
#include <cstddef>                  // size_t
#include <deque>                    // deque
#include <format>                   // format
#include <functional>               // function
#include <optional>                 // nullopt, optional
#include <random>                   // mt19937
#include <ranges>                   // iota
#include <string>                   // string
#include <string_view>              // string_view
#include <utility>                  // exchange, move
#include <vector>                   // vector

namespace {

using ludi::dctl::dxp::null_modem;
using time_point = null_modem::time_point;

constexpr auto start_mark = null_modem::start_mark;
constexpr auto end_mark   = null_modem::end_mark;

// The other side as in the pseudocode of the protocol: it starts over at once, and echoes whatever it reads.
// http://www.mesander.nl/damexchange/pseudnul.htm
class plain_protocol
{
        std::string m_outgoing;
        std::size_t m_num_echoed = 0;
        bool m_is_sending        = false;
        bool m_is_receiving      = false;
        time_point m_deadline;
        std::string m_incoming;
        std::optional<std::string> m_message;

        [[nodiscard]] auto start_sending(time_point now)
                -> std::optional<char>
        {
                m_is_sending = true;
                m_num_echoed = 0;
                m_deadline   = now + null_modem::max_echo_time;
                return start_mark;
        }

public:
        [[nodiscard]] auto is_ready() const
                -> bool
        {
                return m_outgoing.empty();
        }

        void send(std::string_view text)
        {
                m_outgoing = std::format("{}{}{}", start_mark, text, end_mark);
        }

        [[nodiscard]] auto read(char c, time_point now)
                -> std::optional<char>
        {
                if (m_is_sending) {
                        if (c != m_outgoing[m_num_echoed]) {
                                return start_sending(now);
                        }
                        if (++m_num_echoed == m_outgoing.size()) {
                                m_is_sending = false;
                                m_outgoing.clear();
                                return std::nullopt;
                        }
                        m_deadline = now + null_modem::max_echo_time;
                        return m_outgoing[m_num_echoed];
                }
                if (c == start_mark) {
                        m_is_receiving = true;
                        m_incoming.clear();
                } else if (m_is_receiving and c == end_mark) {
                        m_is_receiving = false;
                        m_message      = m_incoming;
                } else {
                        m_incoming.push_back(c);
                }
                return c;
        }

        [[nodiscard]] auto wait(time_point now)
                -> std::optional<char>
        {
                auto const is_due = m_is_sending ? now >= m_deadline : not m_is_receiving and not m_outgoing.empty();
                return is_due ? start_sending(now) : std::nullopt;
        }

        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                return std::exchange(m_message, std::nullopt);
        }
};

// What becomes of a character on its way.
using noise = std::function<std::optional<char>(char)>;

constexpr auto no_noise = [](char c) -> std::optional<char> { return c; };

// One end of a line, with all that it has to send.
template<class Protocol>
struct side
{
        Protocol protocol;
        std::deque<std::string> to_send;
        std::vector<std::string> received = {}; // NOLINT(readability-redundant-member-init)
        std::optional<char> on_its_way    = {}; // NOLINT(readability-redundant-member-init)

        void step(time_point now, std::optional<char> read)
        {
                if (protocol.is_ready() and not to_send.empty()) {
                        protocol.send(to_send.front());
                        to_send.pop_front();
                }
                on_its_way = read ? protocol.read(*read, now) : protocol.wait(now);
                if (auto text = protocol.receive()) {
                        received.push_back(*std::move(text));
                }
        }

        [[nodiscard]] auto is_done() const
                -> bool
        {
                return protocol.is_ready() and to_send.empty() and not on_its_way;
        }
};

// Every character takes a millisecond. Returns how long it takes until both sides have sent everything.
template<class L, class R>
[[nodiscard]] auto run(side<L>& left, side<R>& right, noise const& on_the_line)
        -> std::chrono::milliseconds
{
        constexpr auto max_time = std::chrono::hours(1);

        auto const pass = [&](std::optional<char> c) -> std::optional<char> { return c ? on_the_line(*c) : std::nullopt; };
        auto elapsed    = std::chrono::milliseconds::zero();
        for (; elapsed < max_time and not(left.is_done() and right.is_done()); ++elapsed) {
                auto const now      = time_point(elapsed);
                auto const to_left  = pass(right.on_its_way);
                auto const to_right = pass(left.on_its_way);
                left.step(now, to_left);
                right.step(now, to_right);
        }
        BOOST_CHECK_LT(elapsed, max_time);
        return elapsed;
}

[[nodiscard]] auto numbered(char name, int size)
        -> std::deque<std::string>
{
        auto texts = std::deque<std::string>();
        for (auto const i : std::views::iota(0, size)) {
                texts.push_back(std::format("{}{}", name, i));
        }
        return texts;
}

[[nodiscard]] auto is_all_of(std::vector<std::string> const& received, std::deque<std::string> const& sent)
        -> bool
{
        return std::ranges::equal(received, sent);
}

BOOST_AUTO_TEST_SUITE(DamExchangeNullModem)

BOOST_AUTO_TEST_CASE(EveryCharacterIsEchoed)
{
        auto const now = time_point();
        auto sender    = null_modem(false);
        auto receiver  = null_modem(true);

        BOOST_CHECK(not sender.wait(now));
        sender.send("E00");
        auto c = sender.wait(now);
        for (auto const expected : {start_mark, 'E', '0', '0', end_mark}) {
                BOOST_CHECK(c == expected);
                BOOST_CHECK(not sender.is_ready());
                BOOST_CHECK(not receiver.receive());
                auto const echo = receiver.read(expected, now);
                BOOST_CHECK(echo == expected);
                c = sender.read(expected, now);
        }
        BOOST_CHECK(not c);
        BOOST_CHECK(sender.is_ready());
        BOOST_CHECK(receiver.receive() == "E00");
        BOOST_CHECK(not receiver.receive());
}

BOOST_AUTO_TEST_CASE(ItSaysWhenToAskAgain)
{
        using std::chrono::milliseconds;

        constexpr auto never = time_point::max();

        auto const now = time_point();
        auto sender    = null_modem(false);
        BOOST_CHECK(sender.deadline() == never);

        // It starts over after the time for an echo, which is new with each of them, and is done after the last.
        sender.send("E");
        BOOST_CHECK(sender.wait(now) == start_mark);
        BOOST_CHECK(sender.deadline() == now + null_modem::max_echo_time);
        BOOST_CHECK(not sender.wait(sender.deadline() - milliseconds(1)));
        BOOST_CHECK(sender.wait(sender.deadline()) == start_mark);
        auto const later = now + null_modem::max_echo_time + milliseconds(1);
        for (auto const c : {start_mark, 'E'}) {
                BOOST_CHECK(sender.read(c, later).has_value());
                BOOST_CHECK(sender.deadline() == later + null_modem::max_echo_time);
        }
        BOOST_CHECK(not sender.read(end_mark, later));
        BOOST_CHECK(sender.deadline() == never);

        // After a wrong echo it waits until the line is quiet.
        sender.send("E");
        BOOST_CHECK(sender.wait(later) == start_mark);
        BOOST_CHECK(not sender.read('x', later));
        BOOST_CHECK(sender.deadline() == later + null_modem::quiet_time);
        BOOST_CHECK(sender.wait(sender.deadline()) == start_mark);
}

BOOST_AUTO_TEST_CASE(NothingIsReadOutsideOfTheMarks)
{
        auto const now = time_point();
        auto receiver  = null_modem(true);
        BOOST_CHECK(not receiver.read('E', now));
        BOOST_CHECK(not receiver.read(end_mark, now));
        BOOST_CHECK(not receiver.receive());

        // A message has at most 127 characters.
        BOOST_CHECK(receiver.read(start_mark, now));
        for (auto const i : std::views::iota(0, 128)) { // NOLINT(readability-magic-numbers)
                BOOST_CHECK_EQUAL(receiver.read('C', now).has_value(), i < 127);
        }
        BOOST_CHECK(not receiver.read(end_mark, now));
        BOOST_CHECK(not receiver.receive());
}

BOOST_AUTO_TEST_CASE(WithoutAnEchoItStartsOver)
{
        auto const now = time_point();
        auto sender    = null_modem(false);
        sender.send("E00");
        BOOST_CHECK(sender.wait(now) == start_mark);
        BOOST_CHECK(sender.read(start_mark, now) == 'E');
        BOOST_CHECK(not sender.wait(now + null_modem::max_echo_time / 2));
        BOOST_CHECK(sender.wait(now + null_modem::max_echo_time) == start_mark);
}

// Whoever misses the last echo sends the whole message again.
BOOST_AUTO_TEST_CASE(ARepeatedMessageCountsOnce)
{
        auto const now  = time_point();
        auto receiver   = null_modem(true);
        auto const read = [&](std::string_view text) -> std::optional<std::string> {
                for (auto const c : std::format("{}{}{}", start_mark, text, end_mark)) {
                        BOOST_CHECK(receiver.read(c, now) == c);
                }
                return receiver.receive();
        };
        BOOST_CHECK(read("K0") == "K0");
        BOOST_CHECK(not read("K0"));
        BOOST_CHECK(read("K2") == "K2");
        BOOST_CHECK(read("K0") == "K0");

        // It is a new one after an answer.
        receiver.send("E");
        for (auto c = receiver.wait(now); c; c = receiver.read(*c, now)) {
        }
        BOOST_CHECK(receiver.is_ready());
        BOOST_CHECK(read("K0") == "K0");
}

BOOST_AUTO_TEST_CASE(TwoSidesDoNotEchoEachOthersMarkForever)
{
        auto const now = time_point();
        auto receiver  = null_modem(true);
        BOOST_CHECK(receiver.read(start_mark, now) == start_mark);
        BOOST_CHECK(not receiver.read(start_mark, now));

        // The other side does start over after a while.
        auto const later = now + null_modem::max_echo_time;
        BOOST_CHECK(not receiver.wait(now + null_modem::quiet_time));
        BOOST_CHECK(not receiver.wait(later));
        BOOST_CHECK(receiver.read(start_mark, later) == start_mark);
        BOOST_CHECK(receiver.read('C', later) == 'C');
        BOOST_CHECK(receiver.read(start_mark, later) == start_mark);
}

BOOST_AUTO_TEST_CASE(BothSidesMayStartAtOnce)
{
        auto const from_left  = numbered('C', 20); // NOLINT(readability-magic-numbers)
        auto const from_right = numbered('K', 20); // NOLINT(readability-magic-numbers)
        auto left             = side{.protocol = null_modem(false), .to_send = from_left};
        auto right            = side{.protocol = null_modem(true), .to_send = from_right};
        BOOST_CHECK_LT(run(left, right, no_noise), std::chrono::minutes(1));
        BOOST_CHECK(is_all_of(left.received, from_right));
        BOOST_CHECK(is_all_of(right.received, from_left));
}

BOOST_AUTO_TEST_CASE(ItAlsoWorksWithAProgramThatFollowsThePseudocode)
{
        for (auto const waits_longer : {false, true}) {
                auto const from_left  = numbered('C', 20); // NOLINT(readability-magic-numbers)
                auto const from_right = numbered('K', 20); // NOLINT(readability-magic-numbers)
                auto left             = side{.protocol = null_modem(waits_longer), .to_send = from_left};
                auto right            = side{.protocol = plain_protocol(), .to_send = from_right};
                BOOST_CHECK_LT(run(left, right, no_noise), std::chrono::minutes(5));
                BOOST_CHECK(is_all_of(left.received, from_right));
                BOOST_CHECK(is_all_of(right.received, from_left));
        }
}

// Some characters get lost and others change. Every message still arrives, once and in order.
BOOST_AUTO_TEST_CASE(ItSurvivesABadLine)
{
        for (auto const seed : std::views::iota(0U, 50U)) {
                BOOST_TEST_CONTEXT("seed " << seed)
                {
                        auto engine      = std::mt19937(seed); // NOLINT(bugprone-random-generator-seed,cert-msc51-cpp): the same line every time
                        auto const noisy = [&](char c) -> std::optional<char> {
                                constexpr auto one_in = 200U;
                                switch (engine() % one_in) {
                                        case 0:
                                                return std::nullopt;
                                        case 1:
                                                return static_cast<char>(c ^ 1);
                                        default:
                                                return c;
                                }
                        };
                        auto const from_left  = numbered('C', 20); // NOLINT(readability-magic-numbers)
                        auto const from_right = numbered('K', 20); // NOLINT(readability-magic-numbers)
                        auto left             = side{.protocol = null_modem(false), .to_send = from_left};
                        auto right            = side{.protocol = null_modem(true), .to_send = from_right};
                        BOOST_CHECK_LT(run(left, right, noisy), std::chrono::minutes(30));
                        BOOST_CHECK(is_all_of(left.received, from_right));
                        BOOST_CHECK(is_all_of(right.received, from_left));
                }
        }
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
