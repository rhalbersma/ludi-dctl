//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_NULL_MODEM_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_NULL_MODEM_HPP

#include <ludi/dctl/detail/ui/dxp/message.hpp> // max_size
#include <chrono>                              // milliseconds, seconds, steady_clock
#include <cstddef>                             // size_t
#include <optional>                            // nullopt, optional
#include <string>                              // string
#include <string_view>                         // string_view
#include <utility>                             // exchange, move

namespace ludi::dctl::dxp::inline layer1 {

// One end of the NULMODEM protocol, for a line that carries single characters both ways: it says which character to write after
// each one that was read, and as time goes by. A message goes between two marks, and the other side echoes every character. After
// a wrong echo, or none for five seconds, the message starts over.
// http://www.mesander.nl/damexchange/nulmodem.htm
//
// The protocol does not say what happens when both sides start at once, and take the other's characters for echoes. Here a side
// that reads a wrong echo first waits until the line is quiet, one side longer than the other. If the other side then turns out
// to be starting a message, that one goes first. Only if both send the same text at once does neither side notice.
class null_modem
{
public:
        using time_point = std::chrono::steady_clock::time_point;

        static constexpr auto start_mark = '\xD3';
        static constexpr auto end_mark   = '\xC5';

        static constexpr auto max_echo_time = std::chrono::seconds(5);
        static constexpr auto quiet_time    = std::chrono::milliseconds(100);

private:
        enum class state : unsigned char
        {
                idle,
                sending,
                receiving,
                settling,
        };

        std::chrono::milliseconds m_quiet_time;
        state m_state = state::idle;
        time_point m_deadline;  // when the state ends without another character
        time_point m_started;   // when the message that is coming in did
        std::string m_outgoing; // with its marks, and empty if there is none
        std::size_t m_num_echoed = 0;
        std::string m_incoming;
        std::optional<std::string> m_message;
        std::optional<std::string> m_previous; // the last one that came in, if none went out after it
        char m_last_read = '\0';

        [[nodiscard]] auto start_sending(time_point now)
                -> char
        {
                m_state      = state::sending;
                m_num_echoed = 0;
                m_deadline   = now + max_echo_time;
                return start_mark;
        }

        // The other side has no limit of its own, and starts over within one limit of this side.
        [[nodiscard]] auto start_receiving(time_point now)
                -> char
        {
                m_state    = state::receiving;
                m_started  = now;
                m_deadline = now + 2 * max_echo_time;
                m_incoming.clear();
                return start_mark;
        }

        void settle(char last_read, time_point now)
        {
                m_state     = state::settling;
                m_last_read = last_read;
                m_deadline  = now + m_quiet_time;
        }

        void end_sending()
        {
                m_state = state::idle;
                m_outgoing.clear();
                m_previous.reset();
        }

        [[nodiscard]] auto read_echo(char c, time_point now)
                -> std::optional<char>
        {
                if (c != m_outgoing[m_num_echoed]) {
                        settle(c, now);
                        return std::nullopt;
                }
                if (++m_num_echoed == m_outgoing.size()) {
                        end_sending();
                        return std::nullopt;
                }
                m_deadline = now + max_echo_time;
                return m_outgoing[m_num_echoed];
        }

        [[nodiscard]] auto read_message(char c, time_point now)
                -> std::optional<char>
        {
                if (c == start_mark) {
                        // Without this, two sides that both think they are receiving would echo each other's mark forever.
                        if (m_incoming.empty() and now - m_started < max_echo_time / 2) {
                                settle('\0', now);
                                return std::nullopt;
                        }
                        return start_receiving(now);
                }
                if (c == end_mark) {
                        // It comes twice when the echo of its end got lost.
                        if (m_incoming != m_previous) {
                                m_message = m_incoming;
                        }
                        m_previous = std::move(m_incoming);
                        m_incoming.clear();
                        m_state = state::idle;
                        return c;
                }
                if (m_incoming.size() == max_size) {
                        m_state = state::idle;
                        return std::nullopt;
                }
                m_incoming.push_back(c);
                m_deadline = now + 2 * max_echo_time;
                return c;
        }

public:
        // The two sides should differ in which of them waits longer.
        [[nodiscard]] explicit null_modem(bool waits_longer)
                : m_quiet_time(waits_longer ? 2 * quiet_time : quiet_time)
        {}

        // Whether the last message to send has arrived.
        [[nodiscard]] auto is_ready() const noexcept
                -> bool
        {
                return m_outgoing.empty();
        }

        // When to ask again what there is to write, if no character was read before that.
        [[nodiscard]] auto deadline() const noexcept
                -> time_point
        {
                return m_state == state::idle ? time_point::max() : m_deadline;
        }

        // Only when ready.
        void send(std::string_view text)
        {
                m_outgoing = start_mark;
                m_outgoing += text;
                m_outgoing += end_mark;
                m_num_echoed = 0;
        }

        // The character to write after this one was read, if any.
        [[nodiscard]] auto read(char c, time_point now)
                -> std::optional<char>
        {
                switch (m_state) {
                        case state::sending:
                                return read_echo(c, now);
                        case state::receiving:
                                return read_message(c, now);
                        case state::settling:
                                settle(c, now);
                                return std::nullopt;
                        case state::idle:
                        default:
                                return c == start_mark ? std::optional(start_receiving(now)) : std::nullopt;
                }
        }

        // The character to write now that nothing was read for a while, if any.
        [[nodiscard]] auto wait(time_point now)
                -> std::optional<char>
        {
                if (m_state != state::idle and now < m_deadline) {
                        return std::nullopt;
                }
                if (std::exchange(m_state, state::idle) == state::settling and m_last_read == start_mark) {
                        // It only starts a message of its own once it has all of this one.
                        if (m_num_echoed + 1 == m_outgoing.size()) {
                                end_sending();
                        }
                        return start_receiving(now);
                }
                return m_outgoing.empty() ? std::nullopt : std::optional(start_sending(now));
        }

        // The message that has come in since the last time, if any.
        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                return std::exchange(m_message, std::nullopt);
        }
};

} // namespace ludi::dctl::dxp::inline layer1

#endif // LUDI_DCTL_DETAIL_UI_DXP_NULL_MODEM_HPP
