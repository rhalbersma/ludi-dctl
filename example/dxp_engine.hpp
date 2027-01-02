//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef EXAMPLE_DXP_ENGINE_HPP
#define EXAMPLE_DXP_ENGINE_HPP

#include "connection.hpp"       // connection, default_port, null_modem, tcp_socket
#include "lines.hpp"            // channel
#include "mailbox.hpp"          // mailbox
#include <ludi/dctl/ui/dxp.hpp> // arrival, gamereq, guest, guest_session, host, read_message, session
#include <ludi/dctl/ui/cb.hpp>  // games
#include <ludi/dctl/ui/hub.hpp> // bridge, games
#include <cstdint>              // uint16_t
#include <cstdio>               // stderr
#include <format>               // format
#include <optional>             // optional
#include <print>                // println
#include <stdexcept>            // runtime_error
#include <string>               // string
#include <string_view>          // string_view
#include <thread>               // jthread
#include <utility>              // move
#include <variant>              // holds_alternative, variant

// A program that speaks the DamExchange protocol, at the other end of a connection.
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

// Where the other program is.
struct place
{
        std::string host;
        std::uint16_t port = default_port;
        std::string device = {};    // of a null modem, instead of a host and port // NOLINT(readability-redundant-member-init)
        bool is_to_ask     = false; // whether that program connects to this one and asks for the games, instead of waiting for that
};

// Tells two of these programs apart in a match.
[[nodiscard]] inline auto name_of(place const& p)
        -> std::string
{
        return "DamExchange engine at " + (p.device.empty() ? std::format("{}:{}", p.host, p.port) : p.device);
}

[[nodiscard]] inline auto open(place const& p)
        -> layer1::connection
{
        // Not with a conditional operator: Visual Studio 2022 copies its result, and a connection cannot be copied.
        if (p.device.empty()) {
                return layer1::tcp_socket(not p.is_to_ask, p.host, p.port, [](std::string_view text) -> void { std::println(stderr, "{}", text); });
        }
        return layer1::null_modem(not p.is_to_ask, p.device);
}

template<class Host, template<class, class> class Session, class Channel>
void serve(Channel& c, layer1::connection& line, std::string name)
{
        namespace draughts = hub::games;
        namespace small    = ludi::dctl::cb::games;

        auto h = Host(&line, std::move(name));
        hub::bridge<Channel, Host, Session, draughts::normal, draughts::killer, draughts::breakthrough, draughts::frisian, draughts::losing, small::checkers, small::suicide, small::kingscourt, small::italian, small::pool, small::spanish, small::russian, small::brazilian, small::czech, small::thai>(&c, &h).run();
}

// Puts what the other program says in a mailbox, until it asks for a game.
inline void wait_for_request(layer1::connection& line, mailbox<news>& inbox)
{
        for (auto has_asked = false; not has_asked;) {
                auto text = line.receive();
                if (not text) {
                        throw std::runtime_error("the other program has left without asking for a game");
                }
                auto const m = dxp::read_message(*text);
                has_asked    = m and std::holds_alternative<dxp::gamereq>(*m);
                inbox.push(dxp::arrival(std::move(text)));
        }
}

// Has that program play for one that speaks Hub, whose lines come from listen until there are no more, and to which the others go
// with say. The two have to be set to the same variant. A program that asks for the games itself has to do so before the first line
// gets an answer, as it takes a person to have it ask, and that should not count as thinking time.
template<class Listen, class Say>
void run(place const& p, Listen listen, Say say)
{
        using channel = lines::channel<news, Listen, Say>;

        auto line  = open(p);
        auto inbox = mailbox<news>();
        if (p.is_to_ask) {
                wait_for_request(line, inbox);
        }
        auto const ears = listener(&line, &inbox);
        auto c          = channel(&inbox, std::move(listen), std::move(say));
        if (p.is_to_ask) {
                serve<dxp::guest<layer1::connection>, dxp::guest_session>(c, line, name_of(p));
        } else {
                serve<dxp::host<layer1::connection>, dxp::session>(c, line, name_of(p));
        }
}

} // namespace dxp_engine

#endif // EXAMPLE_DXP_ENGINE_HPP
