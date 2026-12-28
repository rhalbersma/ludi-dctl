//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/pdn.hpp> // formatter, read_games
#include <cstddef>              // size_t
#include <cstdio>               // stderr
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <format>               // format
#include <fstream>              // ifstream
#include <ios>                  // ios
#include <iterator>             // istreambuf_iterator
#include <print>                // print, println
#include <span>                 // span
#include <stdexcept>            // runtime_error
#include <string>               // string

namespace {

// All of a file, or nothing where it is no PDN.
void convert(std::string const& file)
{
        auto stream = std::ifstream(file, std::ios::binary);
        if (not stream) {
                throw std::runtime_error("cannot open the file");
        }
        auto text = std::string();
        for (auto const& g : ludi::dctl::pdn::read_games(std::string(std::istreambuf_iterator<char>(stream), {}))) {
                text += std::format("{:bayeselo}", g);
        }
        std::print("{}", text);
}

} // namespace

// The names and the results of the games in PDN files, as PGN:
//
//     example.results match1.pdn match2.pdn > results.pgn
//
// BayesElo makes a table of ratings and one of the likelihood of superiority of that, with the commands
//
//     readpgn results.pgn
//     elo
//     mm 1 1
//     covariance
//     ratings
//     los 0 9 4
//
// where 9 is the number of players, and 4 the width of a column. A file that is no PDN gets a message, and the others go on.
auto main(int argc, char* argv[])
        -> int
{
        auto status = EXIT_SUCCESS;
        try {
                auto const files = std::span(argv, static_cast<std::size_t>(argc)).subspan(1);
                if (files.empty()) {
                        std::println(stderr, "usage: example.results FILE...");
                        return EXIT_FAILURE;
                }
                for (auto const* const file : files) {
                        try {
                                convert(file);
                        } catch (std::exception const& e) {
                                std::println(stderr, "{}: {}", file, e.what());
                                status = EXIT_FAILURE;
                        }
                }
        } catch (...) {
                return EXIT_FAILURE;
        }
        return status;
}
