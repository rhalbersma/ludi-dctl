//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "mailbox.hpp"          // mailbox
#include <ludi/dctl/ui/hub.hpp> // engine
#include <cstdio>               // fflush, stdout
#include <iostream>             // cin
#include <optional>             // optional
#include <print>                // println
#include <string>               // getline, string
#include <string_view>          // string_view
#include <thread>               // thread

namespace {

// The standard input and output, of which a thread of its own reads the former.
class console
{
        mailbox m_inbox;
        std::thread m_reader;

        void read()
        {
                // The last line is quit, after which nobody would end a wait for more.
                for (std::string text; not text.starts_with("quit") and std::getline(std::cin, text);) {
                        m_inbox.push(text);
                }
                m_inbox.close();
        }

public:
        console()
                : m_reader([this] -> void { read(); })
        {}

        console(console const&)                    = delete;
        auto operator=(console const&) -> console& = delete;

        ~console()
        {
                m_reader.join();
        }

        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                return m_inbox.receive();
        }

        [[nodiscard]] auto poll()
                -> std::optional<std::string>
        {
                return m_inbox.poll();
        }

        [[nodiscard]] auto is_closed()
                -> bool
        {
                return m_inbox.is_closed();
        }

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
