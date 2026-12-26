//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_HUB_GAME_HPP
#define LUDI_DCTL_DETAIL_UI_HUB_GAME_HPP

#include <ludi/dctl/detail/game/draws.hpp> // repetitions
#include <ludi/dctl/detail/variant.hpp>    // variant, variants
#include <concepts>                        // convertible_to
#include <string_view>                     // string_view

namespace ludi::dctl::hub {

// A variant under the name that the protocol has for it.
template<class T>
concept game = requires {
        { T::name } -> std::convertible_to<std::string_view>;
        { T::variant } -> std::convertible_to<dctl::variant>;
};

namespace games {

// The protocol's own. It does not say when they are drawn. Where the rulebook leaves something open, neither side should be
// able to go on forever.

struct normal
{
        static constexpr auto name           = std::string_view("normal");
        static constexpr auto const& variant = variants::international;
};

struct killer
{
        static constexpr auto name           = std::string_view("killer");
        static constexpr auto const& variant = variants::killer;
};

struct breakthrough
{
        static constexpr auto name           = std::string_view("bt");
        static constexpr auto const& variant = variants::breakthrough;
};

struct frisian
{
        static constexpr auto name    = std::string_view("frisian");
        static constexpr auto variant = variants::frisian | repetitions{3};
};

struct losing
{
        static constexpr auto name           = std::string_view("losing");
        static constexpr auto const& variant = variants::giveaway;
};

} // namespace games
} // namespace ludi::dctl::hub

#endif // LUDI_DCTL_DETAIL_UI_HUB_GAME_HPP
