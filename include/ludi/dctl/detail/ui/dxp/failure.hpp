//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_FAILURE_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_FAILURE_HPP

#include <ludi/dctl/detail/ui/dxp/message.hpp> // reason_code
#include <ludi/dctl/detail/ui/hub/bridge.hpp>  // failure

namespace ludi::dctl::dxp {

// Why there is no action from a program that ends the game.
[[nodiscard]] inline auto failure_of(reason_code r)
        -> hub::failure
{
        switch (r) {
                case reason_code::i_give_up:
                        return {.reason = "the other program gives up", .claim = "resign"};
                case reason_code::draw:
                        return {.reason = "the other program ends the game as a draw", .claim = "draw"};
                case reason_code::i_win:
                        return {.reason = "the other program ends the game as won", .claim = "win"};
                case reason_code::unknown:
                default:
                        return {.reason = "the other program ends the game", .claim = ""};
        }
}

} // namespace ludi::dctl::dxp

#endif // LUDI_DCTL_DETAIL_UI_DXP_FAILURE_HPP
