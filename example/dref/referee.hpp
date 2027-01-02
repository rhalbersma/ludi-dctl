//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_EXAMPLE_DREF_REFEREE_HPP
#define LUDI_DCTL_EXAMPLE_DREF_REFEREE_HPP

#include "game.hpp"    // all_variants, entry, find_variant, game, verdict
#include <array>       // array
#include <format>      // format
#include <iterator>    // istream_iterator
#include <memory>      // unique_ptr
#include <ranges>      // drop, iota, subrange
#include <sstream>     // istringstream
#include <string>      // string
#include <string_view> // string_view
#include <utility>     // to_underlying
#include <vector>      // vector

namespace dref {

// It answers one line of text with others, by the referee protocol of Cute Chess: each question has the whole game so far, as
// in UCI. So all that it remembers from one line to the next is the variant, and one process can serve any number of games.
class referee
{
        std::unique_ptr<game> m_start;

public:
        // Every line of the answer ends with a newline, and an empty line has no answer.
        [[nodiscard]] auto answer(std::string const& line)
                -> std::string
        {
                auto in          = std::istringstream(line);
                auto const words = std::vector<std::string>(std::istream_iterator<std::string>(in), {});
                if (words.empty()) {
                        return "";
                }
                if (words.front() == "referee") {
                        return introduction();
                }
                if (words.front() == "variant") {
                        return variant(words.back());
                }
                if (words.front() == "position") {
                        return position(words);
                }
                return error("unknown command " + words.front());
        }

private:
        [[nodiscard]] static auto error(std::string_view what)
                -> std::string
        {
                return std::format("error {}\n", what);
        }

        [[nodiscard]] static auto introduction()
                -> std::string
        {
                auto lines = std::string("id name dref " LUDI_DCTL_DREF_VERSION "\nid author Rein Halbersma\n");
                for (auto const& e : all_variants()) {
                        lines += std::format("variant {}", e.name);
                        for (auto const other : {e.hub_name, e.alias}) {
                                if (not other.empty() and other != e.name) {
                                        lines += std::format(" {}", other);
                                }
                        }
                        lines += '\n';
                }
                return lines + "refereeok\n";
        }

        [[nodiscard]] auto variant(std::string const& name)
                -> std::string
        {
                auto const* const e = find_variant(name);
                if (e == nullptr) {
                        return error("unknown variant " + name);
                }
                m_start = e->create();
                return std::format("board {} {}\ntag GameType {}\nstartpos {}\n", e->width, e->height, e->game_type(), m_start->fen());
        }

        // position startpos|fen FEN [moves MOVE...]
        [[nodiscard]] auto position(std::vector<std::string> const& words) const
                -> std::string
        {
                if (m_start == nullptr) {
                        return error("position before variant");
                }
                auto const g = m_start->clone();
                auto word    = words.begin() + 1;
                if (word != words.end() and *word == "startpos") {
                        ++word;
                } else if (words.end() - word >= 2 and *word == "fen") {
                        if (not g->set_fen(word[1])) {
                                return error("no such position " + word[1]);
                        }
                        word += 2;
                } else {
                        return error("position without startpos or fen");
                }
                if (word != words.end() and *word != "moves") {
                        return error("unknown word " + *word);
                }
                for (auto const& text : std::ranges::subrange(word, words.end()) | std::views::drop(1)) {
                        auto const move = g->find(text);
                        if (not move) {
                                return std::format("illegal {}\n", text);
                        }
                        g->make(*move);
                }
                return state(*g);
        }

        [[nodiscard]] static auto state(game const& g)
                -> std::string
        {
                auto const board = g.fen();
                auto lines       = std::format("position {}\nturn {}\nmoves", board, board.starts_with('W') ? "white" : "black");
                for (auto const m : std::views::iota(0, g.num_moves())) {
                        auto const full  = g.hub(m);
                        auto const brief = g.pdn(m);
                        lines += full == brief ? std::format(" {}", full) : std::format(" {}={}", full, brief);
                }
                constexpr auto names = std::array<std::string_view, 4>{"none", "white", "black", "draw"};
                auto const end       = g.judge();
                return lines + std::format("\nresult {}{}{}\n", names.at(std::to_underlying(end.winner)), end.reason.empty() ? "" : " ", end.reason);
        }
};

} // namespace dref

#endif // LUDI_DCTL_EXAMPLE_DREF_REFEREE_HPP
