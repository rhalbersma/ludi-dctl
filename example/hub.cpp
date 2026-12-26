//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/hub.hpp> // engine
#include <condition_variable>   // condition_variable
#include <cstdio>               // fflush, stdout
#include <iostream>             // cin
#include <mutex>                // mutex, scoped_lock, unique_lock
#include <optional>             // nullopt, optional
#include <print>                // println
#include <queue>                // queue
#include <string>               // getline, string
#include <string_view>          // string_view
#include <thread>               // thread
#include <utility>              // move

namespace {

// The standard input and output. A thread of its own reads ahead, so that a search can look for a line without waiting.
class console
{
        // What the two threads share, which only the one that holds the mutex may touch.
        struct inbox
        {
                std::mutex mutex;
                std::condition_variable has_news;
                std::queue<std::string> lines;
                bool is_at_end = false;
        };

        inbox m_inbox;
        std::thread m_reader;

        void read()
        {
                // The last line is quit, after which nobody would end a wait for more.
                for (std::string text; not text.starts_with("quit") and std::getline(std::cin, text);) {
                        auto const lock = std::scoped_lock(m_inbox.mutex);
                        m_inbox.lines.push(text);
                        m_inbox.has_news.notify_one();
                }
                auto const lock   = std::scoped_lock(m_inbox.mutex);
                m_inbox.is_at_end = true;
                m_inbox.has_news.notify_one();
        }

        [[nodiscard]] auto pop()
                -> std::optional<std::string>
        {
                if (m_inbox.lines.empty()) {
                        return std::nullopt;
                }
                auto text = std::move(m_inbox.lines.front());
                m_inbox.lines.pop();
                return text;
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
                auto lock = std::unique_lock(m_inbox.mutex);
                m_inbox.has_news.wait(lock, [this] -> bool { return m_inbox.is_at_end or not m_inbox.lines.empty(); });
                return pop();
        }

        [[nodiscard]] auto poll()
                -> std::optional<std::string>
        {
                auto const lock = std::scoped_lock(m_inbox.mutex);
                return pop();
        }

        [[nodiscard]] auto is_closed()
                -> bool
        {
                auto const lock = std::scoped_lock(m_inbox.mutex);
                return m_inbox.is_at_end and m_inbox.lines.empty();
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
