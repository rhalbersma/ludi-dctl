//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef DREF_PLAY_HPP
#define DREF_PLAY_HPP

#include <dref/game.hpp> // entry, find_variant, game
#include <algorithm>     // all_of
#include <memory>        // unique_ptr
#include <ranges>        // istream
#include <sstream>       // istringstream
#include <string>        // string
#include <utility>       // move

namespace test {

using game = std::unique_ptr<dref::game>;

[[nodiscard]] inline auto create(std::string const& variant)
        -> game
{
        auto const* const e = dref::find_variant(variant);
        return e == nullptr ? nullptr : e->create();
}

[[nodiscard]] inline auto create(std::string const& variant, std::string const& fen)
        -> game
{
        auto g = create(variant);
        return g != nullptr and g->set_fen(fen) ? std::move(g) : nullptr;
}

// Whether each move in turn is legal, as they are made. There are spaces in between.
[[nodiscard]] inline auto play(dref::game& g, std::string const& moves)
        -> bool
{
        auto in = std::istringstream(moves);
        return std::ranges::all_of(std::views::istream<std::string>(in), [&](std::string const& text) -> bool {
                auto const move = g.find(text);
                if (move) {
                        g.make(*move);
                }
                return move.has_value();
        });
}

} // namespace test

#endif // DREF_PLAY_HPP
