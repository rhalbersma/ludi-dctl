//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef EXAMPLE_DXP_ENGINE_HPP
#define EXAMPLE_DXP_ENGINE_HPP

#include "connection.hpp"       // connection, null_modem, tcp_socket
#include "lines.hpp"            // channel
#include "mailbox.hpp"          // mailbox
#include <ludi/dctl/ui/dxp.hpp> // arrival, host, session
#include <ludi/dctl/ui/cb.hpp>  // games
#include <ludi/dctl/ui/hub.hpp> // bridge, games
#include <cstdint>              // uint16_t
#include <cstdio>               // stderr
#include <optional>             // optional
#include <print>                // println
#include <string>               // string
#include <string_view>          // string_view
#include <thread>               // jthread
#include <utility>              // move
#include <variant>              // variant

// An engine that follows the games of the DamExchange protocol, at the other end of a connection.
namespace dxp_engine {

namespace dxp = ludi::dctl::dxp;
namespace hub = ludi::dctl::hub;

using news = std::variant<std::string, dxp::arrival>;

// Puts the messages of a connection in a mailbox, and closes the connection in the end.
class listener
{
        layer1::connection* m_connection;
        mailbox<news>* m_inbox;
        std::jthread m_thread;

        void listen()
        {
                while (auto text = m_connection->receive()) {
                        m_inbox->push(dxp::arrival(std::move(text)));
                }
                m_inbox->push(dxp::arrival());
        }

public:
        listener(layer1::connection* c, mailbox<news>* inbox)
                : m_connection(c)
                , m_inbox(inbox)
                , m_thread([this] -> void { listen(); })
        {}

        ~listener()
        {
                m_connection->close();
        }

        listener(listener const&)                    = delete;
        listener(listener&&)                         = delete;
        auto operator=(listener const&) -> listener& = delete;
        auto operator=(listener&&) -> listener&      = delete;
};

// With a device it is a null modem, which has no port.
[[nodiscard]] inline auto open(std::string const& host, std::uint16_t port, std::string const& device)
        -> layer1::connection
{
        // Not with a conditional operator: Visual Studio 2022 copies its result, and a connection cannot be copied.
        if (device.empty()) {
                return layer1::tcp_socket(true, host, port, [](std::string_view text) -> void { std::println(stderr, "{}", text); });
        }
        return layer1::null_modem(true, device);
}

// Has that engine play for a program that speaks Hub, whose lines come from listen until there are no more, and to which the
// others go with say. The engine waits at a host and a port, or at the other end of a null modem, which is a device. The two have
// to be set to the same variant.
template<class Listen, class Say>
void run(std::string const& host_name, std::uint16_t port, std::string const& device, Listen listen, Say say)
{
        namespace draughts = hub::games;
        namespace small    = ludi::dctl::cb::games;

        using host    = dxp::host<layer1::connection>;
        using channel = lines::channel<news, Listen, Say>;

        auto line       = open(host_name, port, device);
        auto inbox      = mailbox<news>();
        auto h          = host(&line);
        auto const ears = listener(&line, &inbox);
        auto c          = channel(&inbox, std::move(listen), std::move(say));
        hub::bridge<channel, host, dxp::session, draughts::normal, draughts::killer, draughts::breakthrough, draughts::frisian, draughts::losing, small::checkers, small::suicide, small::kingscourt, small::italian, small::pool, small::spanish, small::russian, small::brazilian, small::czech, small::thai>(&c, &h).run();
}

} // namespace dxp_engine

#endif // EXAMPLE_DXP_ENGINE_HPP
