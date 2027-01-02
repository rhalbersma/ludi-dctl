//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/pdn.hpp> // game, ply, read_games
#include <algorithm>            // find, max, replace_if, stable_sort
#include <cmath>                // erf, log10, sqrt
#include <cstddef>              // size_t
#include <cstdio>               // stderr
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <format>               // format
#include <fstream>              // ifstream
#include <functional>           // greater
#include <ios>                  // ios
#include <iterator>             // istreambuf_iterator
#include <numbers>              // ln10
#include <optional>             // nullopt, optional
#include <print>                // print, println
#include <ranges>               // transform
#include <span>                 // span
#include <stdexcept>            // runtime_error
#include <string>               // string
#include <string_view>          // string_view
#include <variant>              // get_if
#include <vector>               // vector

namespace {

namespace pdn = ludi::dctl::pdn;

// The highest number in a text, or nothing where its squares have letters, as in c3-d4.
[[nodiscard]] auto highest_square(std::string_view text)
        -> std::optional<int>
{
        constexpr auto base = 10;

        auto highest = 0;
        auto number  = 0;
        for (auto const ch : text) {
                if ('a' <= ch and ch <= 'h') {
                        return std::nullopt;
                }
                number  = '0' <= ch and ch <= '9' ? (base * number) + (ch - '0') : 0;
                highest = std::max(highest, number);
        }
        return highest > 0 ? std::optional(highest) : std::nullopt;
}

// Whether 1-0 is a win for black. So it is for CheckerBoard, and others that have it for the side that begins, in checkers, where
// that is black. They don't say which game it is. Without a position the first action tells, as white never begins on the
// squares up to 20. A position on 8x8 is taken to be one of checkers.
[[nodiscard]] auto is_for_black(pdn::game const& g)
        -> bool
{
        constexpr auto last_of_black   = 20;
        constexpr auto last_of_a_board = 32;

        if (g.find("GameType") or g.find("Variant")) {
                return false;
        }
        if (auto const position = g.find("FEN"); position) {
                return highest_square(*position).value_or(last_of_a_board + 1) <= last_of_a_board;
        }
        for (auto const& i : g.items) {
                if (auto const* const first = std::get_if<pdn::ply>(&i.value); first != nullptr) {
                        return highest_square(first->action).value_or(last_of_black + 1) <= last_of_black;
                }
        }
        return false;
}

// What BayesElo is told: the players, by their number, and the results.
class report
{
        struct player
        {
                std::string name;
                int num_wins   = 0;
                int num_losses = 0;
                int num_draws  = 0;
        };

        std::vector<player> m_players;
        std::string m_commands = "prompt off\n";
        int m_num_games        = 0;
        int m_num_skipped      = 0;

        // The points of white, of two.
        [[nodiscard]] static auto points(std::string_view result)
                -> std::optional<int>
        {
                if (result == "2-0" or result == "1-0") {
                        return 2;
                }
                if (result == "1-1" or result == "1/2-1/2") {
                        return 1;
                }
                if (result == "0-2" or result == "0-1") {
                        return 0;
                }
                return std::nullopt;
        }

        // A name is the rest of a line, in which BayesElo has a meaning for three characters: with them it reads and writes files.
        [[nodiscard]] static auto to_parameter(std::string name)
                -> std::string
        {
                std::ranges::replace_if(name, [](char ch) -> bool { return std::string_view("\n\r<>;").contains(ch); }, ' ');
                return name;
        }

        static void count(player& p, int num_points)
        {
                ++(num_points == 2 ? p.num_wins : num_points == 1 ? p.num_draws
                                                                  : p.num_losses);
        }

        [[nodiscard]] auto number_of(std::string_view name)
                -> std::size_t
        {
                auto const it     = std::ranges::find(m_players, name, &player::name);
                auto const number = static_cast<std::size_t>(it - m_players.begin());
                if (it == m_players.end()) {
                        m_players.push_back({.name = std::string(name)});
                        m_commands += std::format("addplayer {}\n", to_parameter(m_players.back().name));
                }
                return number;
        }

public:
        // A game without a result in its tag has the one at its end.
        void add(pdn::game const& g)
        {
                auto const white  = g.find("White").value_or("");
                auto const black  = g.find("Black").value_or("");
                auto const tagged = g.find("Result").value_or("*");
                auto const result = points(tagged != "*" ? tagged : g.result);
                if (white.empty() or white == "?" or black.empty() or black == "?" or not result) {
                        ++m_num_skipped;
                        return;
                }
                auto const w               = number_of(white);
                auto const b               = number_of(black);
                auto const points_of_white = is_for_black(g) ? 2 - *result : *result;
                m_commands += std::format("addresult {} {} {}\n", w, b, points_of_white);
                count(m_players[w], points_of_white);
                count(m_players[b], 2 - points_of_white);
                ++m_num_games;
        }

        [[nodiscard]] auto num_games() const noexcept
                -> int
        {
                return m_num_games;
        }

        [[nodiscard]] auto num_skipped() const noexcept
                -> int
        {
                return m_num_skipped;
        }

        // By how much the first of two players is better, with the margin of 95%, and how likely it is to be the better one. BayesElo
        // leaves out the decimals, and Cute Chess has the same. Normalized Elo is the score in terms of the spread of the results,
        // so that many draws don't hide a difference. There are none where one of them has all the points.
        [[nodiscard]] static auto difference(std::vector<player> const& players)
                -> std::string
        {
                constexpr auto quantile = 1.959963984540054;
                constexpr auto scale    = 400;
                constexpr auto percent  = 100.0;

                if (players.size() != 2) {
                        return "";
                }
                auto const& p     = players.front();
                auto const total  = static_cast<double>(p.num_wins + p.num_losses + p.num_draws);
                auto const win    = p.num_wins / total;
                auto const loss   = p.num_losses / total;
                auto const mean   = (1 + win - loss) / 2;
                auto const spread = std::sqrt(win + loss - ((win - loss) * (win - loss))) / 2; // of the score of a game
                auto const error  = quantile * spread / std::sqrt(total);
                if (p.num_wins + p.num_losses == 0 or mean - error <= 0 or 1 <= mean + error) {
                        return "";
                }
                constexpr auto elo    = [](double score) -> double { return scale * std::log10(score / (1 - score)); };
                auto const margin     = (elo(mean + error) - elo(mean - error)) / 2;
                auto const is_best    = percent / 2 * (1 + std::erf((p.num_wins - p.num_losses) / std::sqrt(2 * (p.num_wins + p.num_losses))));
                auto const normalized = 2 * scale / std::numbers::ln10;
                return std::format("Elo difference: {:.1f} +/- {:.1f}, nElo: {:.1f} +/- {:.1f}, LOS: {:.1f} %\n", elo(mean), margin, normalized * (mean - (1.0 / 2)) / spread, normalized * quantile / std::sqrt(total), is_best);
        }

        // The wins, losses and draws of each player, the best one first, which BayesElo doesn't show.
        [[nodiscard]] auto scores() const
                -> std::string
        {
                auto const points = [](player const& p) -> double {
                        return static_cast<double>((2 * p.num_wins) + p.num_draws) / (p.num_wins + p.num_losses + p.num_draws);
                };
                auto players = m_players;
                std::ranges::stable_sort(players, std::ranges::greater(), points);
                auto const names = players | std::views::transform([](player const& p) -> std::size_t { return p.name.size(); });
                auto const width = std::ranges::max(names);
                auto result      = std::format("{:<{}}  {:>6} {:>6} {:>6}\n", "Name", width, "W", "L", "D");
                for (auto const& p : players) {
                        result += std::format("{:<{}}  {:>6} {:>6} {:>6}\n", p.name, width, p.num_wins, p.num_losses, p.num_draws);
                }
                return result + difference(players);
        }

        // The ratings, and how likely in percent each player is to be better than each other, with the advantage of white and the
        // frequency of draws estimated from the games. An x closes what elo opens, and the last one the program.
        [[nodiscard]] auto commands() const
                -> std::string
        {
                return m_commands + std::format("elo\n  mm 1 1\n  exactdist\n  ratings\n  los 0 {} 3\nx\nx\n", m_players.size());
        }
};

// All of a file, or nothing where it is no PDN.
[[nodiscard]] auto read(std::string const& file)
        -> std::vector<pdn::game>
{
        auto stream = std::ifstream(file, std::ios::binary);
        if (not stream) {
                throw std::runtime_error("cannot open the file");
        }
        return pdn::read_games(std::string(std::istreambuf_iterator<char>(stream), {}));
}

} // namespace

// Ratings of the players in PDN files, by BayesElo, which has 2, 1 and 0 points for a game as draughts has:
//
//     matchreport match1.pdn match2.pdn | bayeselo
//
// The wins, losses and draws go to the screen. A file that is no PDN gets a message, and the others go on. So does a game without
// a result or a name.
auto main(int argc, char* argv[])
        -> int
{
        auto status = EXIT_SUCCESS;
        try {
                auto const files = std::span(argv, static_cast<std::size_t>(argc)).subspan(1);
                if (files.empty()) {
                        std::println(stderr, "usage: matchreport FILE... | bayeselo");
                        return EXIT_FAILURE;
                }
                auto r = report();
                for (auto const* const file : files) {
                        try {
                                for (auto const& g : read(file)) {
                                        r.add(g);
                                }
                        } catch (std::exception const& e) {
                                std::println(stderr, "{}: {}", file, e.what());
                                status = EXIT_FAILURE;
                        }
                }
                if (r.num_skipped() != 0) {
                        std::println(stderr, "{} without a result or the names of both players", r.num_skipped());
                }
                if (r.num_games() == 0) {
                        std::println(stderr, "there are no games to report");
                        return EXIT_FAILURE;
                }
                std::println(stderr, "{}", r.scores());
                std::print("{}", r.commands());
        } catch (...) {
                return EXIT_FAILURE;
        }
        return status;
}
