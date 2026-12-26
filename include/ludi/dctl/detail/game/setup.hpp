//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_GAME_SETUP_HPP
#define LUDI_DCTL_DETAIL_GAME_SETUP_HPP

#include <ludi/dctl/detail/state/color.hpp> // color

namespace ludi::dctl {

// Where a game starts: each side fills its own rows with pawns, up to the empty ones in between.
struct setup
{
        color first_to_move = color::white;
        int num_empty_rows  = 2; // and one more on a board with an odd number of rows

        [[nodiscard]] friend auto operator==(setup const&, setup const&) -> bool = default;
};

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_GAME_SETUP_HPP
