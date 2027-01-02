//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "child_process.hpp"    // child_process
#include "connection.hpp"       // connection, default_port, null_modem, tcp_socket
#include "dxp_match.hpp"        // options, play, set, usage
#include <ludi/dctl/ui/cb.hpp>  // games
#include <ludi/dctl/ui/dxp.hpp> // engine
#include <ludi/dctl/ui/hub.hpp> // client, games, prepare, read_number
#include <chrono>               // seconds
#include <cstddef>              // size_t
#include <cstdint>              // uint16_t
#include <cstdio>               // stderr
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <filesystem>           // current_path, path
#include <format>               // format
#include <optional>             // optional
#include <print>                // println
#include <span>                 // span
#include <stdexcept>            // invalid_argument
#include <string>               // string
#include <string_view>          // string_view
#include <type_traits>          // type_identity
#include <utility>              // in_place, pair
#include <vector>               // vector

namespace {

namespace dxp = ludi::dctl::dxp;
namespace hub = ludi::dctl::hub;

void report(std::string_view text)
{
        std::println(stderr, "{}", text);
}

struct options
{
        dxp_match::options match;
        std::string host                                            = "127.0.0.1";
        std::uint16_t port                                          = default_port;
        std::string serial                                          = {}; // the device of a null modem, instead of a host and port // NOLINT(readability-redundant-member-init)
        std::vector<std::pair<std::string, std::string>> parameters = {}; // of the engine // NOLINT(readability-redundant-member-init)
        std::vector<std::filesystem::path> command                  = {}; // that starts the engine, with its arguments // NOLINT(readability-redundant-member-init)
};

void set(options& o, std::string_view name, std::string_view value)
{
        constexpr auto parameter = std::string_view("param.");

        auto const port = hub::read_number<std::uint16_t>(value);
        if (name == "host") {
                o.host = value;
        } else if (name == "port" and port) {
                o.port = *port;
        } else if (name == "serial") {
                o.serial = value;
        } else if (name.starts_with(parameter)) {
                o.parameters.emplace_back(name.substr(parameter.size()), value);
        } else if (not dxp_match::set(o.match, name, value)) {
                throw std::invalid_argument(std::format("there is no option {}={}", name, value));
        }
}

// The options come before the engine, and are the arguments with an equals sign.
[[nodiscard]] auto read_options(std::span<char const* const> args)
        -> options
{
        auto const side = args.size() > 1 ? std::string_view(args[1]) : std::string_view();
        auto o          = options{.match = {.is_initiator = side == "initiator"}};
        for (auto const* const arg : args.subspan(side == "initiator" or side == "follower" ? 2 : 1)) {
                auto const text  = std::string_view(arg);
                auto const equal = text.find('=');
                if (o.command.empty() and equal != std::string_view::npos) {
                        set(o, text.substr(0, equal), text.substr(equal + 1));
                } else {
                        o.command.emplace_back(text);
                }
        }
        if (o.command.empty()) {
                throw std::invalid_argument(std::format("usage: hub_to_dxp_bridge [follower|initiator] [host=127.0.0.1] [port=27531] [serial=DEVICE] [param.NAME=VALUE]... {} ENGINE [ARGUMENT]...", dxp_match::usage));
        }
        return o;
}

// The other program, which gets some time to end when it is told to.
class engine_process
{
        processes::child_process m_process;

public:
        explicit engine_process(std::vector<std::filesystem::path> const& command)
                : m_process(command.front(), {command.begin() + 1, command.end()}, std::filesystem::current_path())
        {}

        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                return m_process.receive();
        }

        void send(std::string_view text)
        {
                constexpr auto patience = std::chrono::seconds(2);

                m_process.send(text);
                if (text == "quit") {
                        m_process.close_input();
                        m_process.end(patience);
                }
        }
};

[[nodiscard]] auto open(options const& o)
        -> layer1::connection
{
        // Not with a conditional operator: Visual Studio 2022 copies its result, and a connection cannot be copied.
        if (o.serial.empty()) {
                return layer1::tcp_socket(o.match.is_initiator, o.host, o.port, report);
        }
        return layer1::null_modem(o.match.is_initiator, o.serial);
}

template<class Game>
void play(options const& o)
{
        using search_type = hub::client<Game::variant, engine_process>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        auto process    = engine_process(o.command);
        auto const name = hub::prepare(process, Game::name, o.parameters);
        report(std::format("{} is ready to play {}", name, Game::name));

        auto line       = open(o);
        auto const fail = [&line](std::string_view text) -> void {
                report(text);
                line.close(); // as there will be no more moves
        };
        auto e = dxp::engine<Game::variant, layer1::connection, search_type>(&line, name, report, false, std::in_place, &process, fail); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        dxp_match::play<Game>(o.match, name, e);
        line.close();
}

} // namespace

// Has an engine that speaks Hub play with another program over the DamExchange protocol. As the follower it waits for a connection
// from that program, and plays the games that it asks for. As the initiator it connects to that program, which waits, and asks for a
// match. The other side is at a port, or at the other end of a null modem. The two have to be set to the same variant.
// NOLINTNEXTLINE(bugprone-exception-escape): an error in reporting an error may end the program
auto main(int argc, char* argv[]) -> int
{
        namespace games = hub::games;
        namespace small = ludi::dctl::cb::games;

        try {
                auto const o   = read_options(std::span(argv, static_cast<std::size_t>(argc)));
                auto const run = [&]<class... Games>(std::type_identity<Games>...) -> bool {
                        return ((o.match.variant == Games::name and (play<Games>(o), true)) or ...);
                };
                if (not run(std::type_identity<games::normal>(), std::type_identity<games::killer>(), std::type_identity<games::breakthrough>(), std::type_identity<games::frisian>(), std::type_identity<games::losing>(), std::type_identity<small::checkers>(), std::type_identity<small::suicide>(), std::type_identity<small::kingscourt>(), std::type_identity<small::italian>(), std::type_identity<small::pool>(), std::type_identity<small::spanish>(), std::type_identity<small::russian>(), std::type_identity<small::brazilian>(), std::type_identity<small::czech>(), std::type_identity<small::thai>())) {
                        throw std::invalid_argument(std::format("there is no variant {}", o.match.variant));
                }
                return EXIT_SUCCESS;
        } catch (std::exception const& e) {
                report(e.what());
                return EXIT_FAILURE;
        }
}
