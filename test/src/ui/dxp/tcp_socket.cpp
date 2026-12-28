//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/dxp.hpp>     // tcp_socket
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK
#include <format>                   // format
#include <string>                   // string
#include <string_view>              // string_view
#include <vector>                   // vector

namespace {

using ludi::dctl::dxp::tcp_socket;

constexpr auto now = tcp_socket::time_point();

// The messages in what comes in.
[[nodiscard]] auto receive(std::string_view incoming)
        -> std::vector<std::string>
{
        auto protocol = tcp_socket();
        auto messages = std::vector<std::string>();
        for (auto const c : incoming) {
                BOOST_CHECK(not protocol.read(c, now));
                if (auto const text = protocol.receive()) {
                        messages.push_back(*text);
                }
        }
        return messages;
}

BOOST_AUTO_TEST_SUITE(DamExchangeTcpSocket)

BOOST_AUTO_TEST_CASE(ANullCharacterEndsEachMessage)
{
        using namespace std::string_view_literals;

        BOOST_CHECK(receive("E00\0Chello\0K"sv) == (std::vector<std::string>{"E00", "Chello"}));

        auto protocol = tcp_socket();
        BOOST_CHECK(protocol.is_ready());
        BOOST_CHECK(not protocol.wait(now));
        protocol.send("E00");
        BOOST_CHECK(not protocol.is_ready());
        BOOST_CHECK(protocol.deadline() == tcp_socket::time_point::max());
        BOOST_CHECK(protocol.wait(now) == "E00\0"sv);
        BOOST_CHECK(protocol.is_ready());
        BOOST_CHECK(not protocol.wait(now));
}

BOOST_AUTO_TEST_CASE(AMessageHasAtMost127Characters)
{
        constexpr auto max_size = 127UZ;
        auto const longest      = std::string(max_size, 'C');
        auto const too_long     = std::string(max_size + 1, 'C');
        auto const end          = std::string(1, '\0');
        BOOST_CHECK(receive(longest + end) == std::vector{longest});
        BOOST_CHECK(receive(std::format("{}{}E00{}", too_long, end, end)) == std::vector<std::string>{"E00"});
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
