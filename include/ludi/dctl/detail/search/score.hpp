//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_SEARCH_SCORE_HPP
#define LUDI_DCTL_DETAIL_SEARCH_SCORE_HPP

#include <ludi/dctl/detail/eval/weight.hpp>      // Weight
#include <ludi/dctl/detail/util/type_traits.hpp> // board_t, rules_t
#include <ludi/tree/search/score.hpp>            // is_loss, is_win, loss_ply, win_ply

namespace ludi::dctl::detail::search {

// A score in men. A win counts for more than any material, and the sooner it comes, the more.
template<class State>
[[nodiscard]] constexpr auto in_men(int value) noexcept
        -> double
{
        constexpr auto win = 1000.0;
        if (ludi::tree::is_win(value)) {
                return win - ludi::tree::win_ply(value);
        }
        if (ludi::tree::is_loss(value)) {
                return ludi::tree::loss_ply(value) - win;
        }
        return static_cast<double>(value) / eval::Weight<rules_t<State>, board_t<State>>::material[0];
}

} // namespace ludi::dctl::detail::search

#endif // LUDI_DCTL_DETAIL_SEARCH_SCORE_HPP
