//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "game.hpp"          // all_variants, entry, find_variant, game
#include <emscripten/bind.h> // class_, constructor, function, return_value_policy
#include <emscripten/val.h>  // val
#include <memory>            // unique_ptr
#include <ranges>            // iota
#include <string>            // string

// The games for JavaScript, as the WebAssembly module of the perft page of the site: doc/perft/page.mjs.
namespace {

using emscripten::val;

class page_game
{
        dref::entry const* m_variant;
        std::unique_ptr<dref::game> m_game;

public:
        // The name is one that variants or findVariant returned.
        explicit page_game(std::string const& variant)
                : m_variant(dref::find_variant(variant))
                , m_game(m_variant->create())
        {}

        [[nodiscard]] auto width() const
                -> int
        {
                return m_variant->width;
        }

        [[nodiscard]] auto height() const
                -> int
        {
                return m_variant->height;
        }

        // false, and nothing changed, if it is not a legal position
        [[nodiscard]] auto set_fen(std::string const& fen)
                -> bool
        {
                return m_game->set_fen(fen);
        }

        [[nodiscard]] auto fen() const
                -> std::string
        {
                return m_game->fen();
        }

        // The squares in the order of their numbers: what stands there, and where it is with white at the bottom.
        [[nodiscard]] auto squares() const
                -> val
        {
                auto const pieces = m_game->squares(); // after the side to move
                auto result       = val::array();
                for (auto const number : std::views::iota(1, m_variant->num_squares + 1)) {
                        auto const at = m_variant->locate(number);
                        auto square   = val::object();
                        square.set("number", number);
                        square.set("piece", pieces.substr(static_cast<std::string::size_type>(number), 1));
                        square.set("column", at.column);
                        square.set("row", at.row);
                        result.call<void>("push", square);
                }
                return result;
        }

        // The legal moves in the notation of PDN
        [[nodiscard]] auto moves() const
                -> val
        {
                auto result = val::array();
                for (auto const move : std::views::iota(0, m_game->num_moves())) {
                        result.call<void>("push", m_game->pdn(move));
                }
                return result;
        }

        // The squares that it goes from and to
        [[nodiscard]] auto ends(int move) const
                -> val
        {
                auto result = val::array();
                result.call<void>("push", m_game->from(move));
                result.call<void>("push", m_game->dest(move));
                return result;
        }

        void make(int move)
        {
                m_game->make(move);
        }

        void undo()
        {
                static_cast<void>(m_game->undo());
        }

        // The lines of this many moves that start with this one, as a BigInt
        [[nodiscard]] auto perft(int move, int depth, bool every_order) const
                -> long long
        {
                return m_game->perft(move, depth, every_order);
        }
};

[[nodiscard]] auto variants()
        -> val
{
        auto result = val::array();
        for (auto const& e : dref::all_variants()) {
                result.call<void>("push", std::string(e.name));
        }
        return result;
}

// The variant that has this name, or another name for it, or undefined
[[nodiscard]] auto find_variant(std::string const& name)
        -> val
{
        auto const* const e = dref::find_variant(name);
        return e == nullptr ? val::undefined() : val(std::string(e->name));
}

[[nodiscard]] auto version()
        -> std::string
{
        return LUDI_DCTL_DREF_VERSION;
}

} // namespace

EMSCRIPTEN_BINDINGS(dref)
{
        emscripten::function("version", &version);
        emscripten::function("variants", &variants);
        emscripten::function("findVariant", &find_variant);
        emscripten::class_<page_game>("Game")
                .constructor<std::string>()
                .property("width", &page_game::width)
                .property("height", &page_game::height)
                .property("fen", &page_game::fen)
                .property("squares", &page_game::squares)
                .property("moves", &page_game::moves)
                .function("setFen", &page_game::set_fen)
                .function("ends", &page_game::ends)
                .function("make", &page_game::make)
                .function("undo", &page_game::undo)
                .function("perft", &page_game::perft);
}
