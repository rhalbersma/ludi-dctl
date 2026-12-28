//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/state.hpp>       // basic_state
#include <ludi/dctl/state/color.hpp> // color
#include <ludi/dctl/ui/dxp.hpp>      // default_num_actions, end_mark, engine, match, read_text
#include <ludi/dctl/ui/hub.hpp>      // games, read_number
#include <ludi/dctl/ui/pdn.hpp>      // game, line, read, result, to_game
#include <chrono>                    // floor, minutes, seconds, system_clock
#include <cstddef>                   // size_t
#include <cstdint>                   // uint64_t
#include <cstdio>                    // fflush, stderr, stdout
#include <cstdlib>                   // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>                 // exception
#include <format>                    // format
#include <fstream>                   // ofstream
#include <ios>                       // ios
#include <iostream>                  // cin
#include <optional>                  // optional
#include <ostream>                   // flush
#include <print>                     // print, println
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

// The standard input and output, which have the messages and nothing else.
class console
{
        char m_end_mark;

public:
        [[nodiscard]] explicit console(char c)
                : m_end_mark(c)
        {}

        [[nodiscard]] auto receive() const
                -> std::optional<std::string>
        {
                return dxp::read_text(std::cin, m_end_mark);
        }

        void send(std::string_view text) const
        {
                std::print("{}{}", text, m_end_mark);
                std::fflush(stdout);
        }
};

// So there is another place for what is not a message.
void report(std::string_view text)
{
        std::println(stderr, "{}", text);
}

constexpr std::uint64_t default_hash = 64; // MiB

struct options
{
        bool is_initiator                 = false;
        std::string variant               = "normal";
        char end_mark                     = dxp::end_mark;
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
        } else if (name == "end" and (value == "null" or value == "newline")) {
                o.end_mark = value == "null" ? dxp::end_mark : '\n';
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
                throw std::invalid_argument("usage: dxp follow|initiate [variant=normal] [hash=64] [games=2] [minutes=1] [moves=75] [color=white] [ponder=true] [end=null] [pdn=FILE] [opening=FEN]...");
        }
        auto o = options{.is_initiator = std::string_view(args[1]) == "initiate"};
        for (auto const* const arg : args.subspan(2)) {
                auto const text  = std::string_view(arg);
                auto const equal = text.find('=');
                set(o, text.substr(0, equal), equal != std::string_view::npos ? text.substr(equal + 1) : "");
        }
        return o;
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
void play(options const& o)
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
        auto c = console(o.end_mark);
        auto e = dxp::engine<Game::variant, console>(&c, "Ludi", o.hash, report, o.can_ponder); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        if (not o.pdn.empty()) {
                e.on_game([&o, round = 0](auto const& g) mutable -> void { save<Game>(o.pdn, ++round, g); });
        }
        auto const sum = o.is_initiator ? e.initiate(games) : e.follow();
        report(std::format("{} won, {} drawn, {} lost, {} unfinished", sum.wins, sum.draws, sum.losses, sum.unfinished));
}

} // namespace

// Plays draughts with another program over the DamExchange protocol: it follows one that asks for games, or asks for them. It reads
// and writes messages as they are, each with a null character at its end, or with end=newline a line for each, to type by hand. What
// brings them to the other side is another program, such as dxp_line, or for a follower on the network
// socat TCP-LISTEN:27531 EXEC:"dxp follow".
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
                                play<Game>(o);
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
