//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "mailbox.hpp"                                     // mailbox
#include <ludi/dctl/state.hpp>                             // basic_state
#include <ludi/dctl/state/color.hpp>                       // color
#include <ludi/dctl/ui/dxp.hpp>                            // default_num_actions, engine, match, max_size, nulmodem_protocol, tally
#include <ludi/dctl/ui/hub.hpp>                            // games, read_number
#include <ludi/dctl/ui/pdn.hpp>                            // read
#include <boost/asio/as_tuple.hpp>                         // as_tuple
#include <boost/asio/awaitable.hpp>                        // awaitable
#include <boost/asio/buffer.hpp>                           // buffer, dynamic_buffer
#include <boost/asio/co_spawn.hpp>                         // co_spawn
#include <boost/asio/connect.hpp>                          // connect
#include <boost/asio/detached.hpp>                         // detached
#include <boost/asio/experimental/awaitable_operators.hpp> // operator||
#include <boost/asio/io_context.hpp>                       // io_context
#include <boost/asio/ip/address.hpp>                       // make_address
#include <boost/asio/ip/tcp.hpp>                           // tcp
#include <boost/asio/read_until.hpp>                       // read_until
#include <boost/asio/serial_port.hpp>                      // serial_port
#include <boost/asio/steady_timer.hpp>                     // steady_timer
#include <boost/asio/use_awaitable.hpp>                    // use_awaitable
#include <boost/asio/write.hpp>                            // async_write, write
#include <boost/system/error_code.hpp>                     // error_code
#include <atomic>                                          // atomic
#include <chrono>                                          // milliseconds, minutes, steady_clock
#include <cstddef>                                         // size_t
#include <cstdint>                                         // uint16_t, uint64_t
#include <cstdio>                                          // fflush, stderr, stdout
#include <cstdlib>                                         // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>                                       // exception
#include <format>                                          // format
#include <memory>                                          // make_unique, unique_ptr
#include <optional>                                        // optional
#include <print>                                           // println
#include <span>                                            // span
#include <stdexcept>                                       // invalid_argument
#include <string>                                          // string, to_string
#include <string_view>                                     // string_view
#include <thread>                                          // thread
#include <type_traits>                                     // type_identity
#include <utility>                                         // move
#include <variant>                                         // get_if
#include <vector>                                          // vector

namespace {

using boost::asio::ip::tcp;
namespace dxp = ludi::dctl::dxp;
namespace hub = ludi::dctl::hub;

// The two protocols of layer 1 that DamExchange has.
namespace layer1 {

class connection
{
public:
        connection()                                     = default;
        connection(connection const&)                    = delete;
        auto operator=(connection const&) -> connection& = delete;
        virtual ~connection()                            = default;

        [[nodiscard]] virtual auto receive() -> std::optional<std::string> = 0;
        [[nodiscard]] virtual auto poll() -> std::optional<std::string>    = 0;
        virtual void send(std::string_view text)                           = 0;
};

// A connection of the SOCKET protocol, in which a null character ends each message. A thread of its own reads them.
// http://www.mesander.nl/damexchange/sock.htm
class socket final : public connection
{
        tcp::socket m_socket;
        mailbox m_inbox;
        std::thread m_reader;

        // Up to the end of the connection, or to what is no message.
        void read()
        {
                constexpr auto end = '\0';

                auto buffer = std::string();
                auto error  = boost::system::error_code();
                while (true) {
                        auto const size = boost::asio::read_until(m_socket, boost::asio::dynamic_buffer(buffer, dxp::max_size + 1), end, error);
                        if (error) {
                                break;
                        }
                        m_inbox.push(buffer.substr(0, size - 1));
                        buffer.erase(0, size);
                }
                m_inbox.close();
        }

public:
        explicit socket(tcp::socket s)
                : m_socket(std::move(s))
                , m_reader([this] -> void { read(); })
        {}

        socket(socket const&)                    = delete;
        auto operator=(socket const&) -> socket& = delete;

        // The other side may still have the last message to read, and closes the connection after that.
        ~socket() override
        {
                auto ignored = boost::system::error_code();
                m_socket.shutdown(tcp::socket::shutdown_send, ignored); // NOLINT(bugprone-unused-return-value): it returns what it writes
                m_reader.join();
        }

        [[nodiscard]] auto receive()
                -> std::optional<std::string> override
        {
                return m_inbox.receive();
        }

        [[nodiscard]] auto poll()
                -> std::optional<std::string> override
        {
                return m_inbox.poll();
        }

        // Where the other side is gone, the reader finds that out too.
        void send(std::string_view text) override
        {
                auto const message = std::string(text);
                auto ignored       = boost::system::error_code();
                boost::asio::write(m_socket, boost::asio::buffer(message.c_str(), message.size() + 1), ignored);
        }
};

// A serial line between two computers. A thread of its own reads and writes the characters.
// http://www.mesander.nl/damexchange/nulmodem.htm
class nulmodem final : public connection
{
        boost::asio::io_context m_context;
        boost::asio::serial_port m_port;
        dxp::nulmodem_protocol m_protocol;
        mailbox m_inbox;
        mailbox m_outbox;
        std::atomic<bool> m_is_ending = false;
        std::thread m_worker;

        [[nodiscard]] static auto now()
                -> std::chrono::steady_clock::time_point
        {
                return std::chrono::steady_clock::now();
        }

        // Nobody can say that the other side is gone, so that the last messages get some time only.
        [[nodiscard]] auto is_running(std::chrono::steady_clock::time_point& last_time)
                -> bool
        {
                constexpr auto max_time = 3 * dxp::nulmodem_protocol::max_echo_time;

                if (not m_is_ending) {
                        last_time = now() + max_time;
                }
                if (m_protocol.is_ready()) {
                        if (auto const text = m_outbox.poll()) {
                                m_protocol.send(*text);
                        } else if (m_is_ending) {
                                return false;
                        }
                }
                return now() < last_time;
        }

        auto run()
                -> boost::asio::awaitable<void>
        {
                using namespace boost::asio::experimental::awaitable_operators;
                constexpr auto max_wait = std::chrono::milliseconds(10); // for a message to send
                constexpr auto token    = boost::asio::as_tuple(boost::asio::use_awaitable);

                auto timer = boost::asio::steady_timer(m_context);
                for (auto last_time = now(); is_running(last_time);) {
                        auto c = '\0';
                        timer.expires_after(max_wait);
                        auto const first = co_await (m_port.async_read_some(boost::asio::buffer(&c, 1), token) || timer.async_wait(token));

                        auto reply = std::optional<char>();
                        if (auto const* const read = std::get_if<0>(&first)) {
                                if (std::get<0>(*read)) {
                                        break;
                                }
                                reply = m_protocol.read(c, now());
                        } else {
                                reply = m_protocol.wait(now());
                        }
                        if (reply) {
                                if (auto const [error, size] = co_await boost::asio::async_write(m_port, boost::asio::buffer(&*reply, 1), token); error) {
                                        break;
                                }
                        }
                        if (auto text = m_protocol.receive()) {
                                m_inbox.push(*std::move(text));
                        }
                }
                m_inbox.close();
        }

public:
        nulmodem(std::string const& device, bool is_initiator)
                : m_port(m_context, device)
                , m_protocol(not is_initiator)
        {
                using boost::asio::serial_port;
                constexpr auto speed     = 9600U;
                constexpr auto data_bits = 8U;
                m_port.set_option(serial_port::baud_rate(speed));
                m_port.set_option(serial_port::character_size(data_bits));
                m_port.set_option(serial_port::stop_bits(serial_port::stop_bits::one));
                m_port.set_option(serial_port::parity(serial_port::parity::none));
                m_port.set_option(serial_port::flow_control(serial_port::flow_control::none));
                boost::asio::co_spawn(m_context, run(), boost::asio::detached);
                m_worker = std::thread([this] -> void { m_context.run(); });
        }

        nulmodem(nulmodem const&)                    = delete;
        auto operator=(nulmodem const&) -> nulmodem& = delete;

        ~nulmodem() override
        {
                m_is_ending = true;
                m_worker.join();
        }

        [[nodiscard]] auto receive()
                -> std::optional<std::string> override
        {
                return m_inbox.receive();
        }

        [[nodiscard]] auto poll()
                -> std::optional<std::string> override
        {
                return m_inbox.poll();
        }

        void send(std::string_view text) override
        {
                m_outbox.push(std::string(text));
        }
};

} // namespace layer1

// The port of the protocol.
constexpr std::uint16_t default_port = 27'531;

constexpr std::uint64_t default_hash = 64; // MiB

struct options
{
        bool is_initiator                 = false;
        std::string variant               = "normal";
        std::string host                  = "127.0.0.1";
        std::string serial                = {}; // the line of a null modem, instead of a host and port // NOLINT(readability-redundant-member-init)
        std::uint16_t port                = default_port;
        std::uint64_t hash                = default_hash;
        int games                         = 2;
        int minutes                       = 1;
        int moves                         = dxp::default_num_actions;
        bool is_white                     = true;
        std::vector<std::string> openings = {}; // NOLINT(readability-redundant-member-init)
};

template<class T>
[[nodiscard]] auto number(std::string_view text)
        -> T
{
        auto const n = hub::read_number<T>(text);
        if (not n) {
                throw std::invalid_argument(std::format("{} is not a number that will do", text));
        }
        return *n;
}

void set(options& o, std::string_view name, std::string_view value)
{
        if (name == "variant") {
                o.variant = value;
        } else if (name == "host") {
                o.host = value;
        } else if (name == "serial") {
                o.serial = value;
        } else if (name == "port") {
                o.port = number<std::uint16_t>(value);
        } else if (name == "hash") {
                o.hash = number<std::uint64_t>(value);
        } else if (name == "games") {
                o.games = number<int>(value);
        } else if (name == "minutes") {
                o.minutes = number<int>(value);
        } else if (name == "moves") {
                o.moves = number<int>(value);
        } else if (name == "color" and (value == "white" or value == "black")) {
                o.is_white = value == "white";
        } else if (name == "opening") {
                o.openings.emplace_back(value);
        } else {
                throw std::invalid_argument(std::format("there is no option {}={}", name, value));
        }
}

[[nodiscard]] auto read_options(std::span<char const* const> args)
        -> options
{
        if (args.size() < 2 or (std::string_view(args[1]) != "follow" and std::string_view(args[1]) != "initiate")) {
                throw std::invalid_argument("usage: dxp follow|initiate [variant=normal] [host=127.0.0.1] [port=27531] [serial=DEVICE] [hash=64] [games=2] [minutes=1] [moves=75] [color=white] [opening=FEN]...");
        }
        auto o = options{.is_initiator = std::string_view(args[1]) == "initiate"};
        for (auto const* const arg : args.subspan(2)) {
                auto const text  = std::string_view(arg);
                auto const equal = text.find('=');
                set(o, text.substr(0, equal), equal != std::string_view::npos ? text.substr(equal + 1) : "");
        }
        return o;
}

// At once, also where the output goes to a file.
void report(std::string_view text)
{
        std::println("{}", text);
        std::fflush(stdout);
}

// An initiator goes to a follower, which waits for it at one of its own addresses: with host=0.0.0.0 at any of those.
[[nodiscard]] auto open_socket(boost::asio::io_context& context, options const& o)
        -> tcp::socket
{
        if (o.is_initiator) {
                auto s = tcp::socket(context);
                boost::asio::connect(s, tcp::resolver(context).resolve(o.host, std::to_string(o.port)));
                s.set_option(tcp::no_delay(true));
                return s;
        }
        auto a = tcp::acceptor(context, tcp::endpoint(boost::asio::ip::make_address(o.host), o.port));
        report(std::format("waiting for an initiator at {}:{}", o.host, o.port));
        auto s = a.accept();
        s.set_option(tcp::no_delay(true));
        return s;
}

[[nodiscard]] auto open(boost::asio::io_context& context, options const& o)
        -> std::unique_ptr<layer1::connection>
{
        if (o.serial.empty()) {
                return std::make_unique<layer1::socket>(open_socket(context, o));
        }
        return std::make_unique<layer1::nulmodem>(o.serial, o.is_initiator);
}

template<class Game>
void play(layer1::connection& c, options const& o)
{
        using state_type = ludi::dctl::basic_state<Game::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        auto games = dxp::match<state_type>{
                .num_games   = o.games,
                .time        = std::chrono::minutes(o.minutes),
                .num_actions = o.moves,
                .side        = o.is_white ? ludi::dctl::color::white : ludi::dctl::color::black,
        };
        for (auto const& fen : o.openings) {
                games.openings.push_back(ludi::dctl::pdn::read<Game::variant>()(fen)); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        }
        auto e         = dxp::engine<Game::variant, layer1::connection>(&c, "Ludi", o.hash, report); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        auto const sum = o.is_initiator ? e.initiate(games) : e.follow();
        report(std::format("{} won, {} drawn, {} lost, {} unfinished", sum.wins, sum.draws, sum.losses, sum.unfinished));
}

} // namespace

// Plays draughts with another program over the DamExchange protocol: it waits for one that asks for games, or asks for them.
// NOLINTNEXTLINE(bugprone-exception-escape): an error in reporting an error may end the program
auto main(int argc, char* argv[]) -> int
{
        namespace games = ludi::dctl::hub::games;

        try {
                auto const o = read_options(std::span(argv, static_cast<std::size_t>(argc)));

                auto context   = boost::asio::io_context();
                auto const run = [&]<class... Games>(std::type_identity<Games>...) -> bool {
                        auto const try_game = [&]<class Game>(std::type_identity<Game>) -> bool {
                                if (o.variant != Game::name) {
                                        return false;
                                }
                                auto const c = open(context, o);
                                play<Game>(*c, o);
                                return true;
                        };
                        return (try_game(std::type_identity<Games>()) or ...);
                };
                if (not run(std::type_identity<games::normal>(), std::type_identity<games::killer>(), std::type_identity<games::breakthrough>(), std::type_identity<games::frisian>(), std::type_identity<games::losing>())) {
                        throw std::invalid_argument(std::format("there is no variant {}", o.variant));
                }
                return EXIT_SUCCESS;
        } catch (std::exception const& e) {
                std::println(stderr, "{}", e.what());
                return EXIT_FAILURE;
        }
}
