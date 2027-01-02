//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef EXAMPLE_CONNECTION_HPP
#define EXAMPLE_CONNECTION_HPP

#include "mailbox.hpp"                                     // mailbox
#include <ludi/dctl/ui/dxp.hpp>                            // null_modem, tcp_socket
#include <boost/asio/as_tuple.hpp>                         // as_tuple
#include <boost/asio/awaitable.hpp>                        // awaitable
#include <boost/asio/buffer.hpp>                           // buffer, dynamic_buffer
#include <boost/asio/co_spawn.hpp>                         // co_spawn
#include <boost/asio/completion_condition.hpp>             // transfer_at_least
#include <boost/asio/connect.hpp>                          // connect
#include <boost/asio/detached.hpp>                         // detached
#include <boost/asio/experimental/awaitable_operators.hpp> // operator||
#include <boost/asio/io_context.hpp>                       // io_context
#include <boost/asio/ip/address.hpp>                       // make_address
#include <boost/asio/ip/tcp.hpp>                           // tcp
#include <boost/asio/post.hpp>                             // post
#include <boost/asio/read.hpp>                             // async_read
#include <boost/asio/serial_port.hpp>                      // serial_port
#include <boost/asio/steady_timer.hpp>                     // steady_timer
#include <boost/asio/use_awaitable.hpp>                    // use_awaitable
#include <boost/asio/write.hpp>                            // async_write
#include <boost/system/error_code.hpp>                     // error_code
#include <algorithm>                                       // min
#include <chrono>                                          // seconds, steady_clock
#include <cstdint>                                         // uint16_t
#include <format>                                          // format
#include <functional>                                      // function
#include <optional>                                        // optional
#include <stdexcept>                                       // runtime_error
#include <stop_token>                                      // stop_callback, stop_token
#include <string>                                          // string
#include <string_view>                                     // string_view
#include <thread>                                          // jthread
#include <utility>                                         // exchange, move
#include <variant>                                         // get_if

// The two protocols of layer 1 that DamExchange has.
namespace layer1 {

using clock = std::chrono::steady_clock;

inline constexpr auto token = boost::asio::as_tuple(boost::asio::use_awaitable);

// What a protocol has to write is a single character or a whole message.
[[nodiscard]] inline auto view(char const& c) noexcept
        -> std::string_view
{
        return {&c, 1};
}

[[nodiscard]] inline auto view(std::string const& text) noexcept
        -> std::string_view
{
        return text;
}

// At the end, whether the other side closes the line too once it has read everything.
[[nodiscard]] inline auto closes(boost::asio::ip::tcp::socket& s)
        -> bool
{
        auto ignored = boost::system::error_code();
        s.shutdown(boost::asio::ip::tcp::socket::shutdown_send, ignored); // NOLINT(bugprone-unused-return-value): it returns what it writes
        return true;
}

[[nodiscard]] inline auto closes(boost::asio::serial_port const& /* port */)
        -> bool
{
        return false;
}

// Whether what the protocol has to write, if anything, was written.
[[nodiscard]] auto write(auto& line, auto out)
        -> boost::asio::awaitable<bool>
{
        if (out) {
                auto const [error, size] = co_await boost::asio::async_write(line, boost::asio::buffer(view(*out)), token);
                co_return not error;
        }
        co_return true;
}

// Any line with any protocol of layer 1. A thread of its own reads and writes, so that a search in another can go on meanwhile.
class connection
{
        boost::asio::io_context m_context;
        mailbox<std::string> m_inbox;
        mailbox<std::string> m_outbox;
        boost::asio::steady_timer m_timer = boost::asio::steady_timer(m_context); // for the worker only, like the next one
        bool m_has_news                   = false;
        std::jthread m_worker;

        // For another thread, to have the loop below look again at what there is to do. The function runs in the thread of the loop.
        void wake_up()
        {
                boost::asio::post(m_context, [this] -> void {
                        m_has_news = true;
                        m_timer.expires_at(clock::time_point::min());
                });
        }

        // Until the line is closed, or for some time after the end: the other side may be gone. It sleeps until there is something
        // to read or to send, or until the protocol has something to write after a while.
        [[nodiscard]] auto run(auto line, auto protocol, std::stop_token ending)
                -> boost::asio::awaitable<void>
        {
                using namespace boost::asio::experimental::awaitable_operators;
                constexpr auto max_last_time = std::chrono::seconds(15);

                auto const on_ending = std::stop_callback(ending, [this] -> void { wake_up(); });
                auto buffer          = std::string();
                auto last_time       = clock::time_point::max();
                while (clock::now() < last_time) {
                        // Before it looks, so that no news after that gets lost.
                        m_has_news = false;
                        // Asked first, so that all there is to send at the end has been sent.
                        auto const is_ending = ending.stop_requested();
                        if (is_ending and last_time == clock::time_point::max()) {
                                last_time = clock::now() + max_last_time;
                        }
                        if (protocol.is_ready()) {
                                if (auto const text = m_outbox.poll()) {
                                        protocol.send(*text);
                                        m_has_news = true; // there may be more
                                } else if (is_ending and not closes(line)) {
                                        break;
                                }
                        }
                        if (not co_await write(line, protocol.wait(clock::now()))) {
                                break;
                        }

                        // Whichever comes first, what was read is in the buffer.
                        m_timer.expires_at(m_has_news ? clock::time_point::min() : std::min(last_time, protocol.deadline()));
                        auto const first = co_await (boost::asio::async_read(line, boost::asio::dynamic_buffer(buffer), boost::asio::transfer_at_least(1), token) || m_timer.async_wait(token));
                        for (auto const c : std::exchange(buffer, {})) {
                                if (not co_await write(line, protocol.read(c, clock::now()))) {
                                        break;
                                }
                                if (auto text = protocol.receive()) {
                                        m_inbox.push(*std::move(text));
                                }
                        }
                        if (auto const* const read = std::get_if<0>(&first); read != nullptr and std::get<0>(*read)) {
                                break;
                        }
                }
                m_inbox.close();
        }

public:
        // Open makes the line from a context.
        connection(auto open, auto protocol)
                : m_worker([this, l = open(m_context), p = std::move(protocol)](std::stop_token ending) mutable -> void {
                        boost::asio::co_spawn(m_context, run(std::move(l), std::move(p), std::move(ending)), boost::asio::detached);
                        m_context.run();
                })
        {}

        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                return m_inbox.receive();
        }

        [[nodiscard]] auto is_closed()
                -> bool
        {
                return m_inbox.is_closed();
        }

        void send(std::string_view text)
        {
                m_outbox.push(std::string(text));
                wake_up();
        }

        // Has the line closed, once all there is to send has gone out. After that there is nothing more to receive.
        void close()
        {
                m_worker.request_stop();
        }
};

// An initiator goes to a follower, which waits for it at one of its own addresses: with 0.0.0.0 at any of those.
[[nodiscard]] inline auto tcp_socket(bool is_initiator, std::string const& host, std::uint16_t port, std::function<void(std::string_view)> const& log)
        -> connection
{
        auto const open = [&](boost::asio::io_context& context) -> boost::asio::ip::tcp::socket {
                auto s = boost::asio::ip::tcp::socket(context);
                if (is_initiator) {
                        auto error           = boost::system::error_code();
                        auto const addresses = boost::asio::ip::tcp::resolver(context).resolve(host, std::format("{}", port), error);
                        if (error) {
                                throw std::runtime_error(std::format("there is no computer {}", host));
                        }
                        boost::asio::connect(s, addresses, error);
                        if (error) {
                                throw std::runtime_error(std::format("no program is waiting for a connection at {}:{}", host, port));
                        }
                } else {
                        auto a = boost::asio::ip::tcp::acceptor(context, boost::asio::ip::tcp::endpoint(boost::asio::ip::make_address(host == "localhost" ? "127.0.0.1" : host), port));
                        log(std::format("waiting for an initiator at {}:{}", host, port));
                        a.accept(s);
                }
                s.set_option(boost::asio::ip::tcp::no_delay(true));
                return s;
        };
        return {open, ludi::dctl::dxp::tcp_socket()};
}

// A serial line between two computers.
[[nodiscard]] inline auto null_modem(bool is_initiator, std::string const& device)
        -> connection
{
        auto const open = [&](boost::asio::io_context& context) -> boost::asio::serial_port {
                using boost::asio::serial_port;
                constexpr auto speed     = 9600U;
                constexpr auto data_bits = 8U;

                auto p     = serial_port(context);
                auto error = boost::system::error_code();
                p.open(device, error); // NOLINT(bugprone-unused-return-value): it returns what it writes
                if (error) {
                        throw std::runtime_error(std::format("cannot open the serial port {}: {}", device, error.message()));
                }
                p.set_option(serial_port::baud_rate(speed));
                p.set_option(serial_port::character_size(data_bits));
                p.set_option(serial_port::stop_bits(serial_port::stop_bits::one));
                p.set_option(serial_port::parity(serial_port::parity::none));
                p.set_option(serial_port::flow_control(serial_port::flow_control::none));
                return p;
        };
        return {open, ludi::dctl::dxp::null_modem(not is_initiator)};
}

} // namespace layer1

// The port of the protocol.
inline constexpr std::uint16_t default_port = 27'531;

#endif // EXAMPLE_CONNECTION_HPP
