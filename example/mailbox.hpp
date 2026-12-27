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
#include <utility>            // move

// What some threads have for another, which waits for it, or goes on with a search and looks whether there is any.
template<class T>
class mailbox
{
        std::mutex m_mutex;
        std::condition_variable m_has_news;
        std::queue<T> m_items;
        bool m_is_at_end = false;

        [[nodiscard]] auto pop()
                -> std::optional<T>
        {
                if (m_items.empty()) {
                        return std::nullopt;
                }
                auto item = std::move(m_items.front());
                m_items.pop();
                return item;
        }

public:
        void push(T item)
        {
                auto const lock = std::scoped_lock(m_mutex);
                m_items.push(std::move(item));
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
                -> std::optional<T>
        {
                auto lock = std::unique_lock(m_mutex);
                m_has_news.wait(lock, [this] -> bool { return m_is_at_end or not m_items.empty(); });
                return pop();
        }

        [[nodiscard]] auto poll()
                -> std::optional<T>
        {
                auto const lock = std::scoped_lock(m_mutex);
                return pop();
        }

        [[nodiscard]] auto is_closed()
                -> bool
        {
                auto const lock = std::scoped_lock(m_mutex);
                return m_is_at_end and m_items.empty();
        }
};

#endif // EXAMPLE_MAILBOX_HPP
