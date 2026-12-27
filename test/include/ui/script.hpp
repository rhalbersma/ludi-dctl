//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef TEST_UI_SCRIPT_HPP
#define TEST_UI_SCRIPT_HPP

#include <condition_variable> // condition_variable
#include <cstddef>            // size_t
#include <deque>              // deque
#include <initializer_list>   // initializer_list
#include <mutex>              // mutex, scoped_lock, unique_lock
#include <optional>           // nullopt, optional
#include <string>             // string
#include <string_view>        // string_view
#include <utility>            // move
#include <vector>             // vector

namespace ui_suite {

// The other side of an engine, which has its lines ready from the start, and says nothing more after them. A line in parentheses is
// not said: it waits until the engine has sent something that starts with what they have between them, after what the last one of
// these has waited for. So the search in another thread has got to where a test wants it.
class script
{
        std::deque<std::string> m_lines;
        std::mutex m_mutex;
        std::condition_variable m_has_news;
        std::vector<std::string> m_sent;
        std::size_t m_num_seen = 0;

        void wait_for(std::string_view start)
        {
                auto lock = std::unique_lock(m_mutex);
                m_has_news.wait(lock, [&] -> bool {
                        while (m_num_seen < m_sent.size()) {
                                if (m_sent[m_num_seen++].starts_with(start)) {
                                        return true;
                                }
                        }
                        return false;
                });
        }

public:
        script(std::initializer_list<std::string> lines)
                : m_lines(lines)
        {}

        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                while (not m_lines.empty()) {
                        auto text = std::move(m_lines.front());
                        m_lines.pop_front();
                        if (not text.starts_with('(')) {
                                return text;
                        }
                        wait_for(std::string_view(text).substr(1, text.size() - 2));
                }
                return std::nullopt;
        }

        void send(std::string_view text)
        {
                auto const lock = std::scoped_lock(m_mutex);
                m_sent.emplace_back(text);
                m_has_news.notify_one();
        }

        [[nodiscard]] auto sent()
                -> std::vector<std::string>
        {
                auto const lock = std::scoped_lock(m_mutex);
                return m_sent;
        }
};

} // namespace ui_suite

#endif // TEST_UI_SCRIPT_HPP
