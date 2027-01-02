//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/pdn.hpp> // game, read_games
#include <algorithm>            // find, replace_if
#include <cstddef>              // size_t
#include <cstdio>               // stderr
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <format>               // format
#include <fstream>              // ifstream
#include <ios>                  // ios
#include <iterator>             // istreambuf_iterator
#include <optional>             // nullopt, optional
#include <print>                // print, println
#include <span>                 // span
#include <stdexcept>            // runtime_error
#include <string>               // string
#include <string_view>          // string_view
#include <vector>               // vector

namespace {

namespace pdn = ludi::dctl::pdn;

// What BayesElo is told: the players, by their number, and the results.
class report
{
        std::vector<std::string> m_players;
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

        [[nodiscard]] auto player(std::string_view name)
                -> std::size_t
        {
                auto const it     = std::ranges::find(m_players, name);
                auto const number = static_cast<std::size_t>(it - m_players.begin());
                if (it == m_players.end()) {
                        m_players.emplace_back(name);
                        m_commands += std::format("addplayer {}\n", to_parameter(m_players.back()));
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
                auto const w = player(white);
                auto const b = player(black);
                m_commands += std::format("addresult {} {} {}\n", w, b, *result);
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

        // The ratings, and how likely each player is to be better than each other, with the advantage of white and the
        // frequency of draws estimated from the games. An x closes what elo opens, and the last one the program.
        [[nodiscard]] auto commands() const
                -> std::string
        {
                return m_commands + std::format("elo\n  mm 1 1\n  exactdist\n  ratings\n  los 0 {} 4\nx\nx\n", m_players.size());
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
// A file that is no PDN gets a message, and the others go on. So does a game without a result or a name.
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
                std::print("{}", r.commands());
        } catch (...) {
                return EXIT_FAILURE;
        }
        return status;
}
