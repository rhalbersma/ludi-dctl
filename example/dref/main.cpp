//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "referee.hpp" // referee
#include <cstdio>      // stderr
#include <cstdlib>     // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>   // exception
#include <iostream>    // cin, cout, flush
#include <print>       // println
#include <string>      // getline, string

// dref: the referee on standard input and output, until it reads quit or the input ends. A tournament manager starts it as it
// starts an engine, and then needs to know nothing of the game itself.
// NOLINTNEXTLINE(bugprone-exception-escape): an error in reporting an error may end the program
auto main()
        -> int
{
        try {
                auto judge = dref::referee();
                for (auto line = std::string(); std::getline(std::cin, line) and not line.starts_with("quit");) {
                        std::cout << judge.answer(line) << std::flush;
                }
                return EXIT_SUCCESS;
        } catch (std::exception const& e) {
                std::println(stderr, "{}", e.what());
                return EXIT_FAILURE;
        }
}
