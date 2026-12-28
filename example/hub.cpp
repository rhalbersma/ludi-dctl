//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/hub.hpp> // engine
#include <cstdio>               // fflush, stdout
#include <iostream>             // cin
#include <optional>             // nullopt, optional
#include <print>                // println
#include <string>               // getline, string
#include <string_view>          // string_view
#include <utility>              // move

namespace {

// The standard input and output.
struct console
{
        [[nodiscard]] static auto receive()
                -> std::optional<std::string>
        {
                auto text = std::string();
                return std::getline(std::cin, text) ? std::optional(std::move(text)) : std::nullopt;
        }

        // A line of one thread does not get into that of another.
        static void send(std::string_view text)
        {
                std::println("{}", text);
                std::fflush(stdout);
        }
};

} // namespace

// An engine for a graphical interface such as Hub, which starts this program and talks to it over a pipe.
// NOLINTNEXTLINE(bugprone-exception-escape): an error may end the program
auto main() -> int
{
        auto c = console();
        ludi::dctl::hub::engine(&c).run();
}
