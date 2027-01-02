//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "basic_game.hpp"        // breakthrough, giveaway, make_entry
#include "game.hpp"              // entry
#include <ludi/dctl/game.hpp>    // setup
#include <ludi/dctl/ui/hub.hpp>  // frisian
#include <ludi/dctl/variant.hpp> // international, killer
#include <array>                 // array
#include <span>                  // span

namespace dref {

namespace {

// Frisian with five men each, and like that of Hub it ends at the third repetition: https://lidraughts.org/variant/frysk
inline constexpr auto frysk = dctl::hub::games::frisian::variant | dctl::setup{.num_empty_rows = 8};

} // namespace

// The games of Hub, on 100 squares. Its Frisian ends at the third repetition.
auto large_boards()
        -> std::span<entry const>
{
        namespace variants            = dctl::variants;
        static constexpr auto entries = std::array{
                make_entry<variants::international>("international", "normal"),
                make_entry<giveaway<variants::international>>("international-giveaway", "losing"),
                make_entry<breakthrough<variants::international>>("international-breakthrough", "bt", "breakthrough"),
                make_entry<variants::killer>("killer"),
                make_entry<giveaway<variants::killer>>("killer-giveaway"),
                make_entry<breakthrough<variants::killer>>("killer-breakthrough"),
                make_entry<dctl::hub::games::frisian::variant>("frisian"),
                make_entry<giveaway<dctl::hub::games::frisian::variant>>("frisian-giveaway"),
                make_entry<breakthrough<dctl::hub::games::frisian::variant>>("frisian-breakthrough"),
                make_entry<frysk>("frysk"),
                make_entry<giveaway<frysk>>("frysk-giveaway"),
                make_entry<breakthrough<frysk>>("frysk-breakthrough"),
        };
        return entries;
}

} // namespace dref
