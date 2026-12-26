//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_INTERNATIONAL_HPP
#define LUDI_DCTL_DETAIL_RULES_INTERNATIONAL_HPP

#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // rule, rules_def

namespace ludi::dctl {

namespace rules {

// Annex 1 of https://www.fmjd.org/downloads/FMJD_Annexes_2024_8-sig.pdf
// The rules say no to algebraic_notation (2.6 and 8.1), superior_rank_jump (4.2, implied by 3.1), passing_capture (4.11)
// and passing_promotion (3.5 and 4.15).
inline constexpr auto international = rules_def{
        .flags   = rule::long_ranged_king |   // 3.9
                   rule::backward_pawn_jump | // 4.1
                   rule::quantity_precedence, // 4.13
        .pushsep = '-',                       // 8.2.2
        .jumpsep = 'x',                       // 8.2.3
};

} // namespace rules

using international = basic_rules<rules::international>;

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_INTERNATIONAL_HPP
