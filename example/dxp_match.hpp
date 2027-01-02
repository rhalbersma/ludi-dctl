//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef EXAMPLE_DXP_MATCH_HPP
#define EXAMPLE_DXP_MATCH_HPP

#include <ludi/dctl/state.hpp>       // state
#include <ludi/dctl/state/color.hpp> // color
#include <ludi/dctl/ui/dxp.hpp>      // default_num_actions, match
#include <ludi/dctl/ui/hub.hpp>      // read_number
#include <ludi/dctl/ui/pdn.hpp>      // game, line, read, result, to_game
#include <chrono>                    // floor, minutes, seconds, system_clock
#include <cstdio>                    // stderr
#include <format>                    // format
#include <fstream>                   // ofstream
#include <ios>                       // ios
#include <optional>                  // optional
#include <ostream>                   // flush
#include <print>                     // println
#include <stdexcept>                 // invalid_argument
#include <string>                    // string, to_string
#include <string_view>               // string_view
#include <utility>                   // move
#include <vector>                    // vector

// The matches of a program that plays over the DamExchange protocol, as either side.
namespace dxp_match {

struct options
{
        bool is_initiator                 = false;
        std::string variant               = "normal";
        int games                         = 2;
        int minutes                       = 1;
        int moves                         = ludi::dctl::dxp::default_num_actions;
        bool is_white                     = true;
        std::string pdn                   = {}; // the file that gets the games, after what it has // NOLINT(readability-redundant-member-init)
        std::vector<std::string> openings = {}; // NOLINT(readability-redundant-member-init)
};

// For a line about how the program is used.
inline constexpr auto usage = std::string_view("[variant=normal] [games=2] [minutes=1] [moves=75] [color=white] [pdn=FILE] [opening=FEN]...");

template<class T>
[[nodiscard]] auto number(std::string_view text)
        -> T
{
        auto const n = ludi::dctl::hub::read_number<T>(text);
        if (not n) {
                throw std::invalid_argument(std::format("{} is not a number that will do", text));
        }
        return *n;
}

// Tells whether there is such an option.
[[nodiscard]] inline auto set(options& o, std::string_view name, std::string_view value)
        -> bool
{
        if (name == "variant") {
                o.variant = value;
        } else if (name == "games") {
                o.games = number<int>(value);
        } else if (name == "minutes") {
                o.minutes = number<int>(value);
        } else if (name == "moves") {
                o.moves = number<int>(value);
        } else if (name == "color" and (value == "white" or value == "black")) {
                o.is_white = value == "white";
        } else if (name == "pdn") {
                o.pdn = value;
        } else if (name == "opening") {
                o.openings.emplace_back(value);
        } else {
                return false;
        }
        return true;
}

// Adds a game to the end of a file.
template<class Game>
void save(std::string const& file, std::string const& name, int round, auto const& g)
{
        namespace pdn = ludi::dctl::pdn;

        auto const is_white = g.side == ludi::dctl::color::white;
        auto const value    = g.value and not is_white ? std::optional(-*g.value) : g.value;
        auto const today    = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());

        auto game = pdn::game{.tags = {
                                      {.name = "Event", .value = "DamExchange match"},
                                      {.name = "Date", .value = std::format("{:%Y.%m.%d}", today)},
                                      {.name = "Round", .value = std::to_string(round)},
                                      {.name = "White", .value = is_white ? name : g.other_name},
                                      {.name = "Black", .value = is_white ? g.other_name : name},
                                      {.name = "Result", .value = std::string(pdn::result(Game::variant, value))},
                                      {.name = "Variant", .value = std::string(Game::name)},
                              }};
        auto line = pdn::to_game(pdn::line<Game::variant>{.start = g.start, .actions = g.actions}); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        game.tags.append_range(line.tags);
        game.items = std::move(line.items);

        auto stream = std::ofstream(file, std::ios::app);
        stream << std::format("{:pdn}", game) << std::flush;
        if (not stream) {
                std::println(stderr, "the game could not be written to {}", file);
        }
}

// Plays the games that the other side asks for, or asks for them, and tells how they went.
template<class Game>
void play(options const& o, std::string const& name, auto& engine)
{
        using state_type = ludi::dctl::state<Game::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        auto games = ludi::dctl::dxp::match<state_type>{
                .num_games   = o.games,
                .time        = std::chrono::minutes(o.minutes),
                .num_actions = o.moves,
                .side        = o.is_white ? ludi::dctl::color::white : ludi::dctl::color::black,
        };
        for (auto const& fen : o.openings) {
                games.openings.push_back(ludi::dctl::pdn::read<Game::variant>()(fen)); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        }
        if (not o.pdn.empty()) {
                engine.on_game([&o, &name, round = 0](auto const& g) mutable -> void { save<Game>(o.pdn, name, ++round, g); });
        }
        auto const sum = o.is_initiator ? engine.initiate(games) : engine.follow();
        std::println(stderr, "{} won, {} drawn, {} lost, {} unfinished", sum.wins, sum.draws, sum.losses, sum.unfinished);
}

} // namespace dxp_match

#endif // EXAMPLE_DXP_MATCH_HPP
