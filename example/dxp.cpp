//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "connection.hpp"            // connection, default_port, null_modem, tcp_socket
#include <ludi/dctl/state.hpp>       // basic_state
#include <ludi/dctl/state/color.hpp> // color
#include <ludi/dctl/ui/dxp.hpp>      // default_num_actions, engine, match
#include <ludi/dctl/ui/hub.hpp>      // games, read_number
#include <ludi/dctl/ui/pdn.hpp>      // game, line, read, result, to_game
#include <chrono>                    // floor, minutes, seconds, system_clock
#include <cstddef>                   // size_t
#include <cstdint>                   // uint16_t, uint64_t
#include <cstdio>                    // fflush, stderr, stdout
#include <cstdlib>                   // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>                 // exception
#include <format>                    // format
#include <fstream>                   // ofstream
#include <ios>                       // ios
#include <optional>                  // optional
#include <ostream>                   // flush
#include <print>                     // println
#include <span>                      // span
#include <stdexcept>                 // invalid_argument
#include <string>                    // string, to_string
#include <string_view>               // string_view
#include <type_traits>               // type_identity
#include <utility>                   // move
#include <vector>                    // vector

namespace {

namespace dxp = ludi::dctl::dxp;
namespace hub = ludi::dctl::hub;

// At once, also where the output goes to a file.
void report(std::string_view text)
{
        std::println("{}", text);
        std::fflush(stdout);
}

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
        return o.serial.empty() ? layer1::tcp_socket(o.is_initiator, o.host, o.port, report) : layer1::null_modem(o.is_initiator, o.serial);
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
        stream << std::format("{:pdn}", game) << std::flush;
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
