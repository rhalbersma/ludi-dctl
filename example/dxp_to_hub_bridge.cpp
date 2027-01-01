//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "connection.hpp"       // connection, default_port, null_modem, tcp_socket
#include "mailbox.hpp"          // mailbox
#include <ludi/dctl/ui/dxp.hpp> // arrival, host, session
#include <ludi/dctl/ui/cb.hpp>  // games
#include <ludi/dctl/ui/hub.hpp> // bridge, games, read_number
#include <cstddef>              // size_t
#include <cstdint>              // uint16_t
#include <cstdio>               // fflush, stderr, stdout
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <iostream>             // cin
#include <optional>             // optional
#include <print>                // println
#include <span>                 // span
#include <string>               // getline, string
#include <string_view>          // string_view
#include <thread>               // jthread
#include <utility>              // move
#include <variant>              // variant

namespace {

namespace dxp = ludi::dctl::dxp;
namespace hub = ludi::dctl::hub;

using news = std::variant<std::string, dxp::arrival>;

// The standard input, together with the messages of a connection, and the standard output.
class channel
{
        mailbox<news> m_inbox;
        layer1::connection* m_connection;
        std::jthread m_listener;
        std::jthread m_reader;

        void listen()
        {
                while (auto text = m_connection->receive()) {
                        m_inbox.push(dxp::arrival(std::move(text)));
                }
                m_inbox.push(dxp::arrival());
        }

        void read()
        {
                // The last line is quit, after which nobody would end a wait for more.
                for (std::string text; not text.starts_with("quit") and std::getline(std::cin, text);) {
                        m_inbox.push(text);
                }
                m_inbox.close();
        }

public:
        explicit channel(layer1::connection* c)
                : m_connection(c)
                , m_listener([this] -> void { listen(); })
                , m_reader([this] -> void { read(); })
        {}

        ~channel()
        {
                m_connection->close();
        }

        channel(channel const&)                    = delete;
        channel(channel&&)                         = delete;
        auto operator=(channel const&) -> channel& = delete;
        auto operator=(channel&&) -> channel&      = delete;

        [[nodiscard]] auto receive()
                -> std::optional<news>
        {
                return m_inbox.receive();
        }

        static void send(std::string_view text)
        {
                std::println("{}", text);
                std::fflush(stdout);
        }
};

// With a device it is a null modem, which has no port.
[[nodiscard]] auto open(std::string const& host, std::uint16_t port, std::string const& device)
        -> layer1::connection
{
        // Not with a conditional operator: Visual Studio 2022 copies its result, and a connection cannot be copied.
        if (device.empty()) {
                return layer1::tcp_socket(true, host, port, [](std::string_view text) -> void { std::println(stderr, "{}", text); });
        }
        return layer1::null_modem(true, device);
}

} // namespace

// An engine for a program that speaks Hub, made out of one that follows the games of the DamExchange protocol, and waits for that
// at a host and a port, or at the other end of a null modem. The two have to be set to the same variant.
// NOLINTNEXTLINE(bugprone-exception-escape): an error in reporting an error may end the program
auto main(int argc, char* argv[]) -> int
{
        namespace draughts = hub::games;
        namespace small    = ludi::dctl::cb::games;

        constexpr auto serial = std::string_view("serial=");

        auto const args      = std::span(argv, static_cast<std::size_t>(argc));
        auto const host_name = args.size() > 1 ? std::string(args[1]) : std::string();
        auto const is_serial = host_name.starts_with(serial);
        auto const device    = is_serial ? host_name.substr(serial.size()) : std::string();
        auto const port      = args.size() > 2 ? hub::read_number<std::uint16_t>(args[2]) : default_port;
        if (args.size() < 2 or args.size() > (is_serial ? 2U : 3U) or (is_serial and device.empty()) or not port) {
                std::println(stderr, "usage: dxp_to_hub_bridge HOST [PORT] | serial=DEVICE");
                return EXIT_FAILURE;
        }
        try {
                using host = dxp::host<layer1::connection>;

                auto line = open(host_name, *port, device);
                auto h    = host(&line);
                auto c    = channel(&line);
                hub::bridge<channel, host, dxp::session, draughts::normal, draughts::killer, draughts::breakthrough, draughts::frisian, draughts::losing, small::checkers, small::suicide, small::kingscourt, small::italian, small::pool, small::spanish, small::russian, small::brazilian, small::czech, small::thai>(&c, &h).run();
                return EXIT_SUCCESS;
        } catch (std::exception const& e) {
                // The program that speaks Hub shows it to its user.
                std::println("error message={}", hub::quoted(e.what()));
                return EXIT_FAILURE;
        }
}
