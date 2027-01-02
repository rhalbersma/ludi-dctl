//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef EXAMPLE_LINES_HPP
#define EXAMPLE_LINES_HPP

#include "mailbox.hpp" // mailbox
#include <cstdio>      // fflush, stdout
#include <iostream>    // cin
#include <optional>    // nullopt, optional
#include <print>       // println
#include <string>      // getline, string
#include <string_view> // string_view
#include <thread>      // jthread
#include <utility>     // move

// The lines between a bridge and the program that it plays for.
namespace lines {

[[nodiscard]] inline auto from_standard_input()
        -> std::optional<std::string>
{
        auto text = std::string();
        return std::getline(std::cin, text) ? std::optional(std::move(text)) : std::nullopt;
}

inline void to_standard_output(std::string_view text)
{
        std::println("{}", text);
        std::fflush(stdout);
}

// What a bridge receives: the lines of the program, together with the news that others put in the same mailbox.
template<class News, class Listen, class Say>
class channel
{
        mailbox<News>* m_inbox;
        Listen m_listen;
        Say m_say;
        std::jthread m_reader;

        void read()
        {
                // The last line is quit, after which nobody would end a wait for more.
                for (auto has_quit = false; not has_quit;) {
                        auto text = m_listen();
                        has_quit  = not text or text->starts_with("quit");
                        if (text) {
                                m_inbox->push(*std::move(text));
                        }
                }
                m_inbox->close();
        }

public:
        channel(mailbox<News>* inbox, Listen listen, Say say)
                : m_inbox(inbox)
                , m_listen(std::move(listen))
                , m_say(std::move(say))
                , m_reader([this] -> void { read(); })
        {}

        [[nodiscard]] auto receive()
                -> std::optional<News>
        {
                return m_inbox->receive();
        }

        void send(std::string_view text)
        {
                m_say(text);
        }
};

} // namespace lines

#endif // EXAMPLE_LINES_HPP
