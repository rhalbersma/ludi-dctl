//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_POOL_HPP
#define LUDI_DCTL_DETAIL_RULES_POOL_HPP

#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // rule, rules_def

namespace ludi::dctl {

namespace rules {

// https://web.archive.org/web/20200605152217/http://americanpoolcheckers.us/index.php/history/apca-tournament-rules-of-play
// The rules say no to superior_rank_jump (16), passing_promotion (16, 22 and 23), passing_capture (17, 18 and 19) and any
// precedence (20).
inline constexpr auto pool = rules_def{
        .flags = rule::backward_pawn_jump | // 14
                 rule::long_ranged_king,    // 15
};

} // namespace rules

using pool = basic_rules<rules::pool>;

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_POOL_HPP
