//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_ACTION_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_ACTION_HPP

#include <ludi/dctl/detail/ui/dxp/message.hpp> // max_time, move
#include <ludi/geom/labels/numeric.hpp>        // to_numeric
#include <ludi/geom/point.hpp>                 // point
#include <algorithm>                           // min
#include <chrono>                              // round, seconds, steady_clock
#include <cstddef>                             // size_t

namespace ludi::dctl::dxp {

// The move of an action, with the time that it took.
template<class Action>
[[nodiscard]] auto to_move(Action const& a, std::chrono::steady_clock::duration time)
        -> move
{
        auto const number = [](auto sq) -> std::size_t { return ludi::geom::to_numeric(Action::board_type::spec, static_cast<ludi::geom::point>(sq)); };

        auto m = move{.time = std::min(std::chrono::round<std::chrono::seconds>(time), max_time), .from_field = number(a.from()), .to_field = number(a.dest())};
        for (auto const sq : a.captured_pieces()) {
                m.captured_pieces.push_back(number(sq));
        }
        return m;
}

} // namespace ludi::dctl::dxp

#endif // LUDI_DCTL_DETAIL_UI_DXP_ACTION_HPP
