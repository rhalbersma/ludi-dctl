//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "connection.hpp"       // default_port
#include "dxp_engine.hpp"       // run
#include "lines.hpp"            // from_standard_input, to_standard_output
#include <ludi/dctl/ui/hub.hpp> // quoted, read_number
#include <cstddef>              // size_t
#include <cstdint>              // uint16_t
#include <cstdio>               // stderr
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <print>                // println
#include <span>                 // span
#include <string>               // string
#include <string_view>          // string_view

// An engine for a program that speaks Hub, made out of one that follows the games of the DamExchange protocol, and waits for that
// at a host and a port, or at the other end of a null modem. The two have to be set to the same variant.
// NOLINTNEXTLINE(bugprone-exception-escape): an error in reporting an error may end the program
auto main(int argc, char* argv[]) -> int
{
        namespace hub = ludi::dctl::hub;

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
                dxp_engine::run(host_name, *port, device, lines::from_standard_input, lines::to_standard_output);
                return EXIT_SUCCESS;
        } catch (std::exception const& e) {
                // The program that speaks Hub shows it to its user.
                std::println("error message={}", hub::quoted(e.what()));
                return EXIT_FAILURE;
        }
}
