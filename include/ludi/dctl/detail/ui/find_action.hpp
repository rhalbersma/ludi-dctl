//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_FIND_ACTION_HPP
#define LUDI_DCTL_DETAIL_UI_FIND_ACTION_HPP

#include <ludi/dctl/detail/board/mask.hpp>       // basic_mask
#include <ludi/dctl/detail/util/type_traits.hpp> // set_t, square_t
#include <algorithm>                             // all_of, find_if
#include <cstddef>                               // size_t
#include <optional>                              // nullopt, optional
#include <ranges>                                // end, range_value_t
#include <span>                                  // span

namespace ludi::dctl::detail {

// The action with these squares, by their numbers, out of those a state has; the captured ones come in any order.
template<class Actions>
[[nodiscard]] auto find_action(Actions const& actions, std::size_t from, std::size_t dest, std::span<std::size_t const> captured)
        -> std::optional<std::ranges::range_value_t<Actions>>
{
        using board_type = std::ranges::range_value_t<Actions>::board_type;
        using mask_type  = basic_mask<board_type>;

        auto const is_square = [](std::size_t n) -> bool { return 1 <= n and n <= board_type::squares(); };
        auto const square    = [](std::size_t n) -> square_t<mask_type> { return square_t<mask_type>(board_type::from_numeric(n)); };

        if (not is_square(from) or not is_square(dest) or not std::ranges::all_of(captured, is_square)) {
                return std::nullopt;
        }
        auto pieces = set_t<mask_type>();
        for (auto const n : captured) {
                pieces |= square(n);
        }
        auto const it = std::ranges::find_if(actions, [&](auto const& a) -> bool {
                return a.from() == square(from) and a.dest() == square(dest) and a.captured_pieces() == pieces;
        });
        return it != std::ranges::end(actions) ? std::optional(*it) : std::nullopt;
}

} // namespace ludi::dctl::detail

#endif // LUDI_DCTL_DETAIL_UI_FIND_ACTION_HPP
