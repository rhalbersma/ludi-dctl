#ifndef LUDI_DCTL_DETAIL_UI_PDN_GAME_TYPE_HPP
#define LUDI_DCTL_DETAIL_UI_PDN_GAME_TYPE_HPP

//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/detail/rules/checkers.hpp>      // checkers
#include <ludi/dctl/detail/rules/czech.hpp>         // czech
#include <ludi/dctl/detail/rules/frisian.hpp>       // frisian
#include <ludi/dctl/detail/rules/international.hpp> // international
#include <ludi/dctl/detail/rules/italian.hpp>       // italian
#include <ludi/dctl/detail/rules/pool.hpp>          // pool
#include <ludi/dctl/detail/rules/rules.hpp>         // rule, rules_def
#include <ludi/dctl/detail/rules/russian.hpp>       // russian
#include <ludi/dctl/detail/rules/spanish.hpp>       // spanish
#include <ludi/dctl/detail/rules/thai.hpp>          // thai
#include <ludi/dctl/detail/state/color.hpp>         // color
#include <ludi/dctl/detail/variant.hpp>             // variant
#include <ludi/geom/played.hpp>                     // played
#include <array>                                    // array
#include <format>                                   // format
#include <optional>                                 // optional
#include <string>                                   // string
#include <string_view>                              // string_view
#include <utility>                                  // to_underlying

// The kinds of draughts that the standard has a number for.
// https://wiegerw.github.io/pdn/pdf/pdn_standard.pdf, chapter 11
namespace ludi::dctl::pdn {

namespace detail {

struct game_type_row
{
        rules_def rules;
        int number;
};

inline constexpr auto game_types = std::array<game_type_row, 9>{{
        {.rules = rules::international, .number = 20},
        {.rules = rules::checkers, .number = 21},
        {.rules = rules::italian, .number = 22},
        {.rules = rules::pool, .number = 23},
        {.rules = rules::spanish, .number = 24},
        {.rules = rules::russian, .number = 25},
        {.rules = rules::czech, .number = 29},
        {.rules = rules::thai, .number = 31},
        {.rules = rules::frisian, .number = 40},
}};

// The same rules on a board of another width: brazilian, canadian and spantsiretti.
struct resized_type
{
        int number;
        int width;
        int resized;
};

inline constexpr auto resized_types = std::array<resized_type, 3>{{
        {.number = 20, .width = 8, .resized = 26},
        {.number = 20, .width = 12, .resized = 27},
        {.number = 25, .width = 10, .resized = 41},
}};

} // namespace detail

// Zero where the standard has none. The goals are no part of it, nor is the setup: a breakthrough has the number of its rules,
// and so has killer, whose kings alone differ from those of international.
[[nodiscard]] constexpr auto game_type_number(variant const& v) noexcept
        -> int
{
        auto const width = v.board.region.bounding_rect().width();
        auto number      = 0;
        for (auto const& row : detail::game_types) {
                if (row.rules == v.rules - rule::halt_behind_king) {
                        number = row.number;
                }
        }
        for (auto const& type : detail::resized_types) {
                if (type.number == number and type.width == width) {
                        return type.resized;
                }
        }
        return number;
}

// Whether the squares of an action go by letter and digit.
[[nodiscard]] constexpr auto is_algebraic(variant const& v) noexcept
        -> bool
{
        constexpr auto brazilian = 26;
        return contains(v.rules.flags, rule::algebraic_notation) or game_type_number(v) == brazilian;
}

// The one of the rules where that is a colon. The standard leaves it open for thai, whose hyphen its grammar has for a move alone.
[[nodiscard]] constexpr auto capture_separator(variant const& v) noexcept
        -> char
{
        return v.rules.jumpsep == ':' ? ':' : 'x';
}

// The results of a game as the standard has them for a variant, by what it is worth to white: +1, 0 or -1, and nullopt for a
// game that is not finished.
[[nodiscard]] constexpr auto result(variant const& v, std::optional<int> value) noexcept
        -> std::string_view
{
        constexpr auto international = 20;
        constexpr auto canadian      = 27;

        if (not value) {
                return "*";
        }
        auto const n = game_type_number(v);
        if (n == international or n == canadian) {
                return *value > 0 ? "2-0" : *value < 0 ? "0-2"
                                                       : "1-1";
        }
        return *value > 0 ? "1-0" : *value < 0 ? "0-1"
                                               : "1/2-1/2";
}

// The value of the GameType tag, or nullopt where the standard has no number for the rules. The attributes are those of the
// board as it is, which may number its squares from another corner than the standard has it.
[[nodiscard]] inline auto game_type(variant const& v)
        -> std::optional<std::string>
{
        constexpr auto last_corner = 3; // the top right

        auto const number = game_type_number(v);
        if (number == 0) {
                return {};
        }
        auto const is_white = v.setup.first_to_move == color::white;
        auto const bounds   = v.board.region.bounding_rect();
        // The corner of the first square, from the bottom left on, as the side sees it that begins.
        auto const origin = static_cast<int>(std::to_underlying(v.board.origin));
        auto const corner = is_algebraic(v) ? 0 : is_white ? origin
                                                           : last_corner - origin;
        return std::format(
                "{},{},{},{},{}{},{}", number, is_white ? 'W' : 'B', bounds.width(), bounds.height(), is_algebraic(v) ? 'A' : 'N', corner,
                v.board.played == ludi::geom::played::even ? 0 : 1
        );
}

} // namespace ludi::dctl::pdn

#endif // LUDI_DCTL_DETAIL_UI_PDN_GAME_TYPE_HPP
