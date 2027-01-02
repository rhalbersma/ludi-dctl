//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "connection.hpp"       // connection, default_port, null_modem, tcp_socket
#include <ludi/dctl/ui/dxp.hpp> // end_mark, read_text
#include <ludi/dctl/ui/hub.hpp> // read_number
#include <cstddef>              // size_t
#include <cstdint>              // uint16_t
#include <cstdio>               // fclose, fflush, stderr, stdout
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <format>               // format
#include <iostream>             // cin
#include <print>                // print, println
#include <span>                 // span
#include <stdexcept>            // invalid_argument
#include <string>               // string
#include <string_view>          // string_view
#include <thread>               // jthread

namespace {

namespace dxp = ludi::dctl::dxp;

void report(std::string_view text)
{
        std::println(stderr, "{}", text);
}

struct options
{
        bool is_initiator  = false;
        std::string host   = "127.0.0.1";
        std::uint16_t port = default_port;
        std::string serial = {}; // the device of a null modem, instead of a host and port // NOLINT(readability-redundant-member-init)
};

[[nodiscard]] auto read_options(std::span<char const* const> args)
        -> options
{
        if (args.size() < 2 or (std::string_view(args[1]) != "follower" and std::string_view(args[1]) != "initiator")) {
                throw std::invalid_argument("usage: dxp_line follower|initiator [host=127.0.0.1] [port=27531] [serial=DEVICE]");
        }
        auto o = options{.is_initiator = std::string_view(args[1]) == "initiator"};
        for (auto const* const arg : args.subspan(2)) {
                auto const text  = std::string_view(arg);
                auto const equal = text.find('=');
                auto const name  = text.substr(0, equal);
                auto const value = equal != std::string_view::npos ? text.substr(equal + 1) : "";
                auto const port  = ludi::dctl::hub::read_number<std::uint16_t>(value);
                if (name == "host") {
                        o.host = value;
                } else if (name == "port" and port) {
                        o.port = *port;
                } else if (name == "serial") {
                        o.serial = value;
                } else {
                        throw std::invalid_argument(std::format("there is no option {}", text));
                }
        }
        return o;
}

[[nodiscard]] auto open(options const& o)
        -> layer1::connection
{
        // Not with a conditional operator: Visual Studio 2022 copies its result, and a connection cannot be copied.
        if (o.serial.empty()) {
                return layer1::tcp_socket(o.is_initiator, o.host, o.port, report);
        }
        return layer1::null_modem(o.is_initiator, o.serial);
}

} // namespace

// The line between two programs that speak the DamExchange protocol: what comes in from this side goes out at the other, over a
// socket or a null modem, and the other way round. It does not know what the messages say, only where they end. To have one play on
// it: socat EXEC:"dxp follower" EXEC:"dxp_line follower".
// NOLINTNEXTLINE(bugprone-exception-escape): an error in reporting an error may end the program
auto main(int argc, char* argv[]) -> int
{
        try {
                auto line           = open(read_options(std::span(argv, static_cast<std::size_t>(argc))));
                auto const incoming = std::jthread([&] -> void {
                        while (auto const text = line.receive()) {
                                std::print("{}{}", *text, dxp::end_mark);
                                std::fflush(stdout);
                        }
                        std::fclose(stdout); // which tells this side that the other is gone
                });
                while (auto const text = dxp::read_text(std::cin)) {
                        line.send(*text);
                }
                line.close();
                return EXIT_SUCCESS;
        } catch (std::exception const& e) {
                report(e.what());
                return EXIT_FAILURE;
        }
}
