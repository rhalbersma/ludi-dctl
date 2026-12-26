//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_TCP_SOCKET_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_TCP_SOCKET_HPP

#include <ludi/dctl/detail/ui/dxp/message.hpp> // max_size
#include <chrono>                              // steady_clock
#include <optional>                            // nullopt, optional
#include <string>                              // string
#include <string_view>                         // string_view
#include <utility>                             // exchange, move

namespace ludi::dctl::dxp::inline layer1 {

// One end of the SOCKET protocol, with the same functions as that of the NULMODEM protocol. The line takes care of everything
// else, so that there is only a null character to end each message.
// http://www.mesander.nl/damexchange/esocket.htm
class tcp_socket
{
public:
        using time_point = std::chrono::steady_clock::time_point;

        static constexpr auto end_mark = '\0';

private:
        std::optional<std::string> m_outgoing; // with its mark
        std::string m_incoming;
        std::optional<std::string> m_message;

public:
        // Whether the last message to send is on its way.
        [[nodiscard]] auto is_ready() const noexcept
                -> bool
        {
                return not m_outgoing.has_value();
        }

        // When to ask again what there is to write, if no character was read before that: never.
        [[nodiscard]] static constexpr auto deadline() noexcept
                -> time_point
        {
                return time_point::max();
        }

        // Only when ready.
        void send(std::string_view text)
        {
                m_outgoing.emplace(text).push_back(end_mark);
        }

        // Nothing has to be written after a character was read.
        [[nodiscard]] auto read(char c, time_point /* now */)
                -> std::optional<std::string>
        {
                if (c != end_mark) {
                        // One more than fits, by which to know that this is no message.
                        if (m_incoming.size() <= max_size) {
                                m_incoming.push_back(c);
                        }
                } else if (auto text = std::exchange(m_incoming, {}); text.size() <= max_size) {
                        m_message = std::move(text);
                }
                return std::nullopt;
        }

        // What there is to write, if anything.
        [[nodiscard]] auto wait(time_point /* now */)
                -> std::optional<std::string>
        {
                return std::exchange(m_outgoing, std::nullopt);
        }

        // The message that has come in since the last time, if any.
        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                return std::exchange(m_message, std::nullopt);
        }
};

} // namespace ludi::dctl::dxp::inline layer1

#endif // LUDI_DCTL_DETAIL_UI_DXP_TCP_SOCKET_HPP
