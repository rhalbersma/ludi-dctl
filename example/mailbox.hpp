//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef EXAMPLE_MAILBOX_HPP
#define EXAMPLE_MAILBOX_HPP

#include <condition_variable> // condition_variable
#include <mutex>              // mutex, scoped_lock, unique_lock
#include <optional>           // nullopt, optional
#include <queue>              // queue
#include <string>             // string
#include <utility>            // move

// The texts that one thread reads ahead, so that a search in another can look for one without waiting.
class mailbox
{
        std::mutex m_mutex;
        std::condition_variable m_has_news;
        std::queue<std::string> m_texts;
        bool m_is_at_end = false;

        [[nodiscard]] auto pop()
                -> std::optional<std::string>
        {
                if (m_texts.empty()) {
                        return std::nullopt;
                }
                auto text = std::move(m_texts.front());
                m_texts.pop();
                return text;
        }

public:
        void push(std::string text)
        {
                auto const lock = std::scoped_lock(m_mutex);
                m_texts.push(std::move(text));
                m_has_news.notify_one();
        }

        // After this there is nothing more to come.
        void close()
        {
                auto const lock = std::scoped_lock(m_mutex);
                m_is_at_end     = true;
                m_has_news.notify_one();
        }

        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                auto lock = std::unique_lock(m_mutex);
                m_has_news.wait(lock, [this] -> bool { return m_is_at_end or not m_texts.empty(); });
                return pop();
        }

        [[nodiscard]] auto poll()
                -> std::optional<std::string>
        {
                auto const lock = std::scoped_lock(m_mutex);
                return pop();
        }

        [[nodiscard]] auto is_closed()
                -> bool
        {
                auto const lock = std::scoped_lock(m_mutex);
                return m_is_at_end and m_texts.empty();
        }
};

#endif // EXAMPLE_MAILBOX_HPP
