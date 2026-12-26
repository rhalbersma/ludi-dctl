//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_CZECH_HPP
#define LUDI_DCTL_DETAIL_RULES_CZECH_HPP

#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // rule, rules_def

namespace ludi::dctl {

namespace rules {

// http://www.damweb.cz/pravidla/cdfull.html
// The rules say no to backward_pawn_jump (4.1).
inline constexpr auto czech = rules_def{
        .flags   = rule::algebraic_notation | // 2.6
                   rule::long_ranged_king |   // 3.9
                   rule::modality_precedence, // 4.14
        .jumpsep = 'x',                       // 8.2(c) and 9.1(b)
};

} // namespace rules

using czech = basic_rules<rules::czech>;

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_CZECH_HPP
