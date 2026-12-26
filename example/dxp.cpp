//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "mailbox.hpp"                                     // mailbox
#include <ludi/dctl/state.hpp>                             // basic_state
#include <ludi/dctl/state/color.hpp>                       // color
#include <ludi/dctl/ui/dxp.hpp>                            // default_num_actions, engine, match, null_modem, tcp_socket, tally
#include <ludi/dctl/ui/hub.hpp>                            // games, read_number
#include <ludi/dctl/ui/pdn.hpp>                            // game, line, read, result, to_game, write_game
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
#include <chrono>                                          // floor, minutes, seconds, steady_clock, system_clock
#include <cstddef>                                         // size_t
#include <cstdint>                                         // uint16_t, uint64_t
#include <cstdio>                                          // fflush, stderr, stdout
#include <cstdlib>                                         // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>                                       // exception
#include <format>                                          // format
#include <fstream>                                         // ofstream
#include <ios>                                             // ios
#include <optional>                                        // optional
#include <ostream>                                         // flush
#include <print>                                           // println
#include <span>                                            // span
#include <stdexcept>                                       // invalid_argument
#include <stop_token>                                      // stop_callback, stop_token
#include <string>                                          // string, to_string
#include <string_view>                                     // string_view
#include <thread>                                          // jthread
#include <type_traits>                                     // type_identity
#include <utility>                                         // exchange, move
#include <variant>                                         // get_if
#include <vector>                                          // vector

namespace {

using boost::asio::ip::tcp;
namespace dxp = ludi::dctl::dxp;
namespace hub = ludi::dctl::hub;

// At once, also where the output goes to a file.
void report(std::string_view text)
{
        std::println("{}", text);
        std::fflush(stdout);
}

// The two protocols of layer 1 that DamExchange has.
namespace layer1 {

using clock = std::chrono::steady_clock;

constexpr auto token = boost::asio::as_tuple(boost::asio::use_awaitable);

// What a protocol has to write is a single character or a whole message.
[[nodiscard]] auto view(char const& c) noexcept
        -> std::string_view
{
        return {&c, 1};
}

[[nodiscard]] auto view(std::string const& text) noexcept
        -> std::string_view
{
        return text;
}

// At the end, whether the other side closes the line too once it has read everything.
[[nodiscard]] auto closes(tcp::socket& s)
        -> bool
{
        auto ignored = boost::system::error_code();
        s.shutdown(tcp::socket::shutdown_send, ignored); // NOLINT(bugprone-unused-return-value): it returns what it writes
        return true;
}

[[nodiscard]] auto closes(boost::asio::serial_port const& /* port */)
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
        mailbox m_inbox;
        mailbox m_outbox;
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

        [[nodiscard]] auto poll()
                -> std::optional<std::string>
        {
                return m_inbox.poll();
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
};

// An initiator goes to a follower, which waits for it at one of its own addresses: with 0.0.0.0 at any of those.
[[nodiscard]] auto tcp_socket(bool is_initiator, std::string const& host, std::uint16_t port)
        -> connection
{
        auto const open = [&](boost::asio::io_context& context) -> tcp::socket {
                auto s = tcp::socket(context);
                if (is_initiator) {
                        boost::asio::connect(s, tcp::resolver(context).resolve(host, std::to_string(port)));
                } else {
                        auto a = tcp::acceptor(context, tcp::endpoint(boost::asio::ip::make_address(host), port));
                        report(std::format("waiting for an initiator at {}:{}", host, port));
                        a.accept(s);
                }
                s.set_option(tcp::no_delay(true));
                return s;
        };
        return {open, dxp::tcp_socket()};
}

// A serial line between two computers.
[[nodiscard]] auto null_modem(bool is_initiator, std::string const& device)
        -> connection
{
        auto const open = [&](boost::asio::io_context& context) -> boost::asio::serial_port {
                using boost::asio::serial_port;
                constexpr auto speed     = 9600U;
                constexpr auto data_bits = 8U;

                auto p = serial_port(context, device);
                p.set_option(serial_port::baud_rate(speed));
                p.set_option(serial_port::character_size(data_bits));
                p.set_option(serial_port::stop_bits(serial_port::stop_bits::one));
                p.set_option(serial_port::parity(serial_port::parity::none));
                p.set_option(serial_port::flow_control(serial_port::flow_control::none));
                return p;
        };
        return {open, dxp::null_modem(not is_initiator)};
}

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
        bool can_ponder                   = true;
        std::string pdn                   = {}; // the file that gets the games, after what it has // NOLINT(readability-redundant-member-init)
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
        } else if (name == "ponder" and (value == "true" or value == "false")) {
                o.can_ponder = value == "true";
        } else if (name == "pdn") {
                o.pdn = value;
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
                throw std::invalid_argument("usage: dxp follow|initiate [variant=normal] [host=127.0.0.1] [port=27531] [serial=DEVICE] [hash=64] [games=2] [minutes=1] [moves=75] [color=white] [ponder=true] [pdn=FILE] [opening=FEN]...");
        }
        auto o = options{.is_initiator = std::string_view(args[1]) == "initiate"};
        for (auto const* const arg : args.subspan(2)) {
                auto const text  = std::string_view(arg);
                auto const equal = text.find('=');
                set(o, text.substr(0, equal), equal != std::string_view::npos ? text.substr(equal + 1) : "");
        }
        return o;
}

[[nodiscard]] auto open(options const& o)
        -> layer1::connection
{
        return o.serial.empty() ? layer1::tcp_socket(o.is_initiator, o.host, o.port) : layer1::null_modem(o.is_initiator, o.serial);
}

// Adds a game to the end of a file.
template<class Game>
void save(std::string const& file, int round, auto const& g)
{
        namespace pdn = ludi::dctl::pdn;

        auto const is_white = g.side == ludi::dctl::color::white;
        auto const value    = g.value and not is_white ? std::optional(-*g.value) : g.value;
        auto const today    = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());

        auto game = pdn::game{.tags = {
                                      {.name = "Event", .value = "DamExchange match"},
                                      {.name = "Date", .value = std::format("{:%Y.%m.%d}", today)},
                                      {.name = "Round", .value = std::to_string(round)},
                                      {.name = "White", .value = is_white ? "Ludi" : g.other_name},
                                      {.name = "Black", .value = is_white ? g.other_name : "Ludi"},
                                      {.name = "Result", .value = std::string(pdn::result(Game::variant, value))},
                                      {.name = "Variant", .value = std::string(Game::name)},
                              }};
        auto line = pdn::to_game(pdn::line<Game::variant>{.start = g.start, .actions = g.actions}); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        game.tags.append_range(line.tags);
        game.items = std::move(line.items);

        auto stream = std::ofstream(file, std::ios::app);
        stream << pdn::write_game(game) << std::flush;
        if (not stream) {
                report(std::format("the game could not be written to {}", file));
        }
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
        auto e = dxp::engine<Game::variant, layer1::connection>(&c, "Ludi", o.hash, report, o.can_ponder); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        if (not o.pdn.empty()) {
                e.on_game([&o, round = 0](auto const& g) mutable -> void { save<Game>(o.pdn, ++round, g); });
        }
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

                auto const run = [&]<class... Games>(std::type_identity<Games>...) -> bool {
                        auto const try_game = [&]<class Game>(std::type_identity<Game>) -> bool {
                                if (o.variant != Game::name) {
                                        return false;
                                }
                                auto c = open(o);
                                play<Game>(c, o);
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
