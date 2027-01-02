//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_CB_GAME_HPP
#define LUDI_DCTL_DETAIL_UI_CB_GAME_HPP

#include <ludi/dctl/detail/game/goals.hpp>      // goals
#include <ludi/dctl/detail/ui/cb/interface.hpp> // board_size, game_type
#include <ludi/dctl/detail/variant.hpp>         // variant, variants
#include <ludi/geom/region.hpp>                 // IWYU pragma: keep; rect
#include <concepts>                             // convertible_to, same_as
#include <string_view>                          // string_view
#include <type_traits>                          // remove_cv_t

namespace ludi::dctl::cb {

// A variant on the 8x8 board, with its name and the type that CheckerBoard is to take it for.
template<class T>
concept game = requires {
        { T::name } -> std::convertible_to<std::string_view>;
        { T::variant } -> std::convertible_to<dctl::variant>;
        requires std::same_as<std::remove_cv_t<decltype(T::type)>, game_type>;
        requires T::variant.board.region.bounding_rect() == ludi::geom::rect(static_cast<int>(board_size), static_cast<int>(board_size));
};

namespace games {

struct checkers
{
        static constexpr auto name           = std::string_view("checkers");
        static constexpr auto type           = game_type::english;
        static constexpr auto const& variant = variants::checkers;
};

// The next two move as in checkers, so CheckerBoard takes them for that. Only the engine knows who wins.

struct suicide
{
        static constexpr auto name           = std::string_view("suicide");
        static constexpr auto type           = game_type::english;
        static constexpr auto const& variant = variants::suicide;
};

struct kingscourt
{
        static constexpr auto name           = std::string_view("kingscourt");
        static constexpr auto type           = game_type::english;
        static constexpr auto const& variant = variants::kingscourt;
};

struct italian
{
        static constexpr auto name           = std::string_view("italian");
        static constexpr auto type           = game_type::italian;
        static constexpr auto const& variant = variants::italian;
};

struct pool
{
        static constexpr auto name           = std::string_view("pool");
        static constexpr auto type           = game_type::pool;
        static constexpr auto const& variant = variants::pool;
};

struct spanish
{
        static constexpr auto name           = std::string_view("spanish");
        static constexpr auto type           = game_type::spanish;
        static constexpr auto const& variant = variants::spanish;
};

struct russian
{
        static constexpr auto name           = std::string_view("russian");
        static constexpr auto type           = game_type::russian;
        static constexpr auto const& variant = variants::russian;
};

// It moves as in the one before, which CheckerBoard takes it for.
struct russian_giveaway
{
        static constexpr auto name    = std::string_view("russian-giveaway");
        static constexpr auto type    = game_type::russian;
        static constexpr auto variant = variants::russian | goals::misere;
};

struct brazilian
{
        static constexpr auto name           = std::string_view("brazilian");
        static constexpr auto type           = game_type::brazilian;
        static constexpr auto const& variant = variants::brazilian;
};

struct czech
{
        static constexpr auto name           = std::string_view("czech");
        static constexpr auto type           = game_type::czech;
        static constexpr auto const& variant = variants::czech;
};

// CheckerBoard sets up three rows of pawns, so a game has to start from a position of its own, with two.
struct thai
{
        static constexpr auto name           = std::string_view("thai");
        static constexpr auto type           = game_type::thai;
        static constexpr auto const& variant = variants::thai;
};

} // namespace games
} // namespace ludi::dctl::cb

#endif // LUDI_DCTL_DETAIL_UI_CB_GAME_HPP
