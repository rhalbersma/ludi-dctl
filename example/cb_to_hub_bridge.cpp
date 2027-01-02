//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "cb_engine.hpp"        // run
#include "lines.hpp"            // from_standard_input, to_standard_output
#include <ludi/dctl/ui/hub.hpp> // quoted
#include <cstddef>              // size_t
#include <cstdio>               // stderr
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <optional>             // nullopt, optional
#include <print>                // println
#include <span>                 // span
#include <string>               // string

// An engine for a program that speaks Hub, made out of one for CheckerBoard. It is to start in the folder of CheckerBoard, where
// the engines look for their files.
// NOLINTNEXTLINE(bugprone-exception-escape): an error in reporting an error may end the program
auto main(int argc, char* argv[]) -> int
{
        auto const args = std::span(argv, static_cast<std::size_t>(argc));
        if (args.size() != 2 and args.size() != 3) {
                std::println(stderr, "usage: cb_to_hub_bridge LIBRARY [GAME]");
                return EXIT_FAILURE;
        }
        try {
                cb_engine::run(args[1], args.size() == 3 ? std::optional<std::string>(args[2]) : std::nullopt, lines::from_standard_input, lines::to_standard_output);
                return EXIT_SUCCESS;
        } catch (std::exception const& e) {
                // The program that speaks Hub shows it to its user.
                std::println("error message={}", ludi::dctl::hub::quoted(e.what()));
                return EXIT_FAILURE;
        }
}
