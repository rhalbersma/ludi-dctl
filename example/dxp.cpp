//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "inbox.hpp"                   // inbox
#include <ludi/dctl/state.hpp>         // basic_state
#include <ludi/dctl/state/color.hpp>   // color
#include <ludi/dctl/ui/dxp.hpp>        // engine, match, tally
#include <ludi/dctl/ui/hub.hpp>        // games, read_number
#include <ludi/dctl/ui/pdn.hpp>        // read
#include <boost/asio/buffer.hpp>       // buffer, dynamic_buffer
#include <boost/asio/connect.hpp>      // connect
#include <boost/asio/io_context.hpp>   // io_context
#include <boost/asio/ip/address.hpp>   // make_address
#include <boost/asio/ip/tcp.hpp>       // tcp
#include <boost/asio/read_until.hpp>   // read_until
#include <boost/asio/write.hpp>        // write
#include <boost/system/error_code.hpp> // error_code
#include <chrono>                      // minutes
#include <cstddef>                     // size_t
#include <cstdint>                     // uint16_t, uint64_t
#include <cstdio>                      // fflush, stderr, stdout
#include <cstdlib>                     // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>                   // exception
#include <format>                      // format
#include <optional>                    // optional
#include <print>                       // println
#include <span>                        // span
#include <stdexcept>                   // invalid_argument
#include <string>                      // string, to_string
#include <string_view>                 // string_view
#include <thread>                      // thread
#include <type_traits>                 // type_identity
#include <utility>                     // move
#include <vector>                      // vector

namespace {

using boost::asio::ip::tcp;
namespace dxp = ludi::dctl::dxp;
namespace hub = ludi::dctl::hub;

// Of its own, since the system has a function of that name.
namespace layer1 {

// A connection of the SOCKET protocol, in which a null character ends each message. A thread of its own reads them.
// http://www.mesander.nl/damexchange/sock.htm
class socket
{
        tcp::socket m_socket;
        inbox m_inbox;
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
        ~socket()
        {
                auto ignored = boost::system::error_code();
                m_socket.shutdown(tcp::socket::shutdown_send, ignored); // NOLINT(bugprone-unused-return-value): it returns what it writes
                m_reader.join();
        }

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

        // Where the other side is gone, the reader finds that out too.
        void send(std::string_view text)
        {
                auto const message = std::string(text);
                auto ignored       = boost::system::error_code();
                boost::asio::write(m_socket, boost::asio::buffer(message.c_str(), message.size() + 1), ignored);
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
                throw std::invalid_argument("usage: dxp follow|initiate [variant=normal] [host=127.0.0.1] [port=27531] [hash=64] [games=2] [minutes=1] [moves=75] [color=white] [opening=FEN]...");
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
[[nodiscard]] auto open(boost::asio::io_context& context, options const& o)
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

template<class Game>
void play(layer1::socket& c, options const& o)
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
        auto e         = dxp::engine<Game::variant, layer1::socket>(&c, "Ludi", o.hash, report); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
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
                                auto context = boost::asio::io_context();
                                auto c       = layer1::socket(open(context, o));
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
