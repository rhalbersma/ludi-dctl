//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "basic_game.hpp"        // breakthrough, giveaway, make_entry
#include "game.hpp"              // entry
#include <ludi/dctl/variant.hpp> // checkers, italian, pool, spanish
#include <array>                 // array
#include <span>                  // span

namespace dref {

// The games on 64 squares whose rules number them.
auto numbered_boards()
        -> std::span<entry const>
{
        namespace variants            = dctl::variants;
        static constexpr auto entries = std::array{
                make_entry<variants::checkers>("checkers"),
                make_entry<giveaway<variants::checkers>>("checkers-giveaway", "suicide", "suicidecheckers"),
                make_entry<breakthrough<variants::checkers>>("checkers-breakthrough", "kingscourt"),
                make_entry<variants::italian>("italian"),
                make_entry<giveaway<variants::italian>>("italian-giveaway"),
                make_entry<breakthrough<variants::italian>>("italian-breakthrough"),
                make_entry<variants::pool>("pool"),
                make_entry<giveaway<variants::pool>>("pool-giveaway"),
                make_entry<breakthrough<variants::pool>>("pool-breakthrough"),
                make_entry<variants::spanish>("spanish"),
                make_entry<giveaway<variants::spanish>>("spanish-giveaway"),
                make_entry<breakthrough<variants::spanish>>("spanish-breakthrough"),
        };
        return entries;
}

} // namespace dref
