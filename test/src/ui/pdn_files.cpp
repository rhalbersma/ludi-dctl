//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/pdn.hpp>     // game, read_games, read_line
#include <ludi/dctl/variant.hpp>    // checkers, czech, international, italian, russian, variant
#include <boost/test/unit_test.hpp> // BOOST_AUTO_TEST_CASE, BOOST_AUTO_TEST_SUITE, BOOST_AUTO_TEST_SUITE_END, BOOST_CHECK, BOOST_CHECK_EQUAL, BOOST_CHECK_THROW, BOOST_TEST_CONTEXT
#include <algorithm>                // contains
#include <array>                    // array
#include <cstddef>                  // size_t
#include <filesystem>               // directory_iterator, path
#include <format>                   // format
#include <fstream>                  // ifstream
#include <ios>                      // ios
#include <iterator>                 // istreambuf_iterator
#include <stdexcept>                // invalid_argument
#include <string>                   // string
#include <string_view>              // string_view
#include <vector>                   // vector

// The files that come with the PDN 3.0 standard, for its grammars to be tested with: https://github.com/wiegerw/pdn/tree/main/games.
// The build fetches them, at the commit that test/CMakeLists.txt pins. A parser should read those in one folder, and refuse
// those in the other. And the games are played here, by the rules of their variant.

namespace {

using namespace ludi::dctl;
using namespace std::literals;

constexpr auto folder = std::string_view(LUDI_DCTL_PDN_FILES);

[[nodiscard]] auto read_file(std::filesystem::path const& name)
        -> std::vector<pdn::game>
{
        auto in = std::ifstream(name, std::ios::binary);
        return pdn::read_games(std::string(std::istreambuf_iterator(in), {}));
}

[[nodiscard]] auto write(std::vector<pdn::game> const& games)
        -> std::string
{
        auto text = std::string();
        for (auto const& g : games) {
                text += std::format("{}\n", g);
        }
        return text;
}

// Whether all actions of a game are legal, and say which they are
template<variant const& V>
[[nodiscard]] auto is_played(pdn::game const& g)
        -> bool
{
        try {
                return pdn::read_line<V>(g).rest.empty(); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        } catch (std::invalid_argument const&) {
                return false; // the position that it starts from
        }
}

struct file
{
        std::string_view name;
        std::size_t num_games;
        auto (*play)(pdn::game const&) -> bool;
};

constexpr auto files = std::array{
        file{.name = "090417ronde12.pdn", .num_games = 7, .play = &is_played<variants::international>},
        file{.name = "Campionato Assoluto 2005.pdn", .num_games = 53, .play = &is_played<variants::italian>},
        file{.name = "Cat.B1.pdn", .num_games = 37, .play = &is_played<variants::international>},
        file{.name = "Cat.D1.pdn", .num_games = 19, .play = &is_played<variants::international>},
        file{.name = "DUTCH96H.pdn", .num_games = 13, .play = &is_played<variants::international>},
        file{.name = "OCA_2.0.pdn", .num_games = 43, .play = &is_played<variants::checkers>},
        file{.name = "PROF2.pdn", .num_games = 16, .play = &is_played<variants::international>},
        file{.name = "PWCP 2a.pdn", .num_games = 59, .play = &is_played<variants::international>},
        file{.name = "PWCP_2.pdn", .num_games = 51, .play = &is_played<variants::international>},
        file{.name = "Principles of Strategy.pdn", .num_games = 16, .play = &is_played<variants::checkers>},
        file{.name = "Tricks traps and shots.pdn", .num_games = 91, .play = &is_played<variants::checkers>},
        file{.name = "alphanumeric.pdn", .num_games = 1, .play = &is_played<variants::russian>},
        file{.name = "beginner.pdn", .num_games = 58, .play = &is_played<variants::checkers>},
        file{.name = "borderclassics.pdn", .num_games = 183, .play = &is_played<variants::checkers>},
        file{.name = "bridges.pdn", .num_games = 267, .play = &is_played<variants::checkers>},
        file{.name = "candidate95.pdn", .num_games = 8, .play = &is_played<variants::international>},
        file{.name = "fen.pdn", .num_games = 3, .play = &is_played<variants::international>},
        file{.name = "gameterminator.pdn", .num_games = 1, .play = &is_played<variants::international>},
        file{.name = "gem.pdn", .num_games = 162, .play = &is_played<variants::checkers>},
        file{.name = "goulds.pdn", .num_games = 262, .play = &is_played<variants::checkers>},
        file{.name = "inferno.pdn", .num_games = 68, .play = &is_played<variants::checkers>},
        file{.name = "kurnik.pdn", .num_games = 4, .play = &is_played<variants::international>},
        file{.name = "linecomment.pdn", .num_games = 1, .play = &is_played<variants::international>},
        file{.name = "lpc.pdn", .num_games = 100, .play = &is_played<variants::checkers>},
        file{.name = "movestrength.pdn", .num_games = 1, .play = &is_played<variants::international>},
        file{.name = "mrcd2000kval.pdn", .num_games = 40, .play = &is_played<variants::czech>},
        file{.name = "mrcd2006.pdn", .num_games = 44, .play = &is_played<variants::czech>},
        file{.name = "mrcd2007.pdn", .num_games = 102, .play = &is_played<variants::czech>},
        file{.name = "nk ronde 01.pdn", .num_games = 7, .play = &is_played<variants::international>},
        file{.name = "nk ronde 02.pdn", .num_games = 7, .play = &is_played<variants::international>},
        file{.name = "nk2003-amsterdam.pdn", .num_games = 33, .play = &is_played<variants::international>},
        file{.name = "rk ronde 12.pdn", .num_games = 7, .play = &is_played<variants::international>},
        file{.name = "schildpad.pdn", .num_games = 34, .play = &is_played<variants::international>},
        file{.name = "string.pdn", .num_games = 1, .play = &is_played<variants::international>},
        file{.name = "unicode.pdn", .num_games = 1, .play = &is_played<variants::international>},
        file{.name = "ussr1947.pdn", .num_games = 153, .play = &is_played<variants::russian>},
        file{.name = "variation.pdn", .num_games = 1, .play = &is_played<variants::international>},
        file{.name = "windragon.pdn", .num_games = 1, .play = &is_played<variants::international>},
        file{.name = "wk2003.pdn", .num_games = 23, .play = &is_played<variants::international>},
};

// The games that cannot be played, and why not
struct exception
{
        std::string_view name;
        std::size_t number; // from 1
        std::string_view reason;
};

constexpr auto ambiguous = "two captures have the squares that it names, and it does not name one in between"sv;
constexpr auto no_color  = "its position does not say who is to move"sv;
constexpr auto promoted  = "its position has a man where it promotes"sv;

constexpr auto exceptions = std::array{
        exception{.name = "Campionato Assoluto 2005.pdn", .number = 46, .reason = ambiguous},
        exception{.name = "Tricks traps and shots.pdn", .number = 57, .reason = ambiguous},
        exception{.name = "Tricks traps and shots.pdn", .number = 90, .reason = ambiguous},
        exception{.name = "beginner.pdn", .number = 10, .reason = promoted},
        exception{.name = "fen.pdn", .number = 1, .reason = no_color},
        exception{.name = "goulds.pdn", .number = 93, .reason = promoted},
        exception{.name = "lpc.pdn", .number = 36, .reason = promoted},
        exception{.name = "lpc.pdn", .number = 63, .reason = promoted},
        exception{.name = "lpc.pdn", .number = 65, .reason = promoted},
        exception{.name = "lpc.pdn", .number = 73, .reason = promoted},
        exception{.name = "schildpad.pdn", .number = 3, .reason = ambiguous},
        exception{.name = "schildpad.pdn", .number = 7, .reason = ambiguous},
};

[[nodiscard]] auto why_not(std::string_view name, std::size_t number)
        -> std::string_view
{
        for (auto const& e : exceptions) {
                if (e.name == name and e.number == number) {
                        return e.reason;
                }
        }
        return {};
}

BOOST_AUTO_TEST_SUITE(PDNFiles)

BOOST_AUTO_TEST_CASE(TheListHasEveryFile)
{
        auto num_files = 0UZ;
        for (auto const& entry : std::filesystem::directory_iterator(std::filesystem::path(folder) / "succeed")) {
                auto const name = entry.path().filename().string();
                BOOST_TEST_CONTEXT(name)
                {
                        BOOST_CHECK(std::ranges::contains(files, name, &file::name));
                }
                ++num_files;
        }
        BOOST_CHECK_EQUAL(num_files, files.size());
}

BOOST_AUTO_TEST_CASE(TheGamesAreReadAndPlayed) // NOLINT(readability-function-cognitive-complexity): the macros of the checks
{
        for (auto const& f : files) {
                auto const games = read_file(std::filesystem::path(folder) / "succeed" / f.name);
                BOOST_TEST_CONTEXT(f.name)
                {
                        BOOST_CHECK_EQUAL(games.size(), f.num_games);
                        auto number = 0UZ;
                        for (auto const& g : games) {
                                ++number;
                                auto const reason = why_not(f.name, number);
                                BOOST_TEST_CONTEXT("game " << number << ": " << reason)
                                {
                                        BOOST_CHECK_EQUAL(f.play(g), reason.empty());
                                }
                        }
                }
        }
}

BOOST_AUTO_TEST_CASE(WhatIsWrittenIsReadTheSame)
{
        for (auto const& f : files) {
                BOOST_TEST_CONTEXT(f.name)
                {
                        auto const text = write(read_file(std::filesystem::path(folder) / "succeed" / f.name));
                        BOOST_CHECK(write(pdn::read_games(text)) == text);
                }
        }
}

BOOST_AUTO_TEST_CASE(TheFilesWithErrorsAreRefused)
{
        auto num_files = 0;
        for (auto const& entry : std::filesystem::directory_iterator(std::filesystem::path(folder) / "fail")) {
                BOOST_TEST_CONTEXT(entry.path().filename().string())
                {
                        BOOST_CHECK_THROW(static_cast<void>(read_file(entry.path())), std::invalid_argument);
                }
                ++num_files;
        }
        BOOST_CHECK_EQUAL(num_files, 8);
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace
