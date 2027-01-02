//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "basic_game.hpp"        // breakthrough, giveaway, make_entry
#include "game.hpp"              // entry
#include <ludi/dctl/variant.hpp> // brazilian, czech, russian, thai
#include <array>                 // array
#include <span>                  // span

namespace dref {

// The games on 64 squares whose rules name them as in chess, and Thai, which has no rulebook that says.
auto lettered_boards()
        -> std::span<entry const>
{
        namespace variants            = dctl::variants;
        static constexpr auto entries = std::array{
                make_entry<variants::russian>("russian"),
                make_entry<giveaway<variants::russian>>("russian-giveaway"),
                make_entry<breakthrough<variants::russian>>("russian-breakthrough"),
                make_entry<variants::brazilian>("brazilian"),
                make_entry<giveaway<variants::brazilian>>("brazilian-giveaway"),
                make_entry<breakthrough<variants::brazilian>>("brazilian-breakthrough"),
                make_entry<variants::czech>("czech"),
                make_entry<giveaway<variants::czech>>("czech-giveaway"),
                make_entry<breakthrough<variants::czech>>("czech-breakthrough"),
                make_entry<variants::thai>("thai"),
                make_entry<giveaway<variants::thai>>("thai-giveaway"),
                make_entry<breakthrough<variants::thai>>("thai-breakthrough"),
        };
        return entries;
}

} // namespace dref
