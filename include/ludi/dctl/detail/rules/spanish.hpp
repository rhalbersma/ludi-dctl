//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_SPANISH_HPP
#define LUDI_DCTL_DETAIL_RULES_SPANISH_HPP

#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // rule, rules_def

namespace ludi::dctl {

namespace rules {

// https://www.fmjd.org/sections/pt/Portuguese%20-%20Spanish%20Draughts_Rules_2026_EN%20.pdf
// The rules say no to passing_promotion (3.1(e)), backward_pawn_jump (3.4(a)), modality_precedence (3.7(e)) and
// passing_capture (3.7(f)).
inline constexpr auto spanish = rules_def{
        .flags = rule::long_ranged_king |    // 3.2(a)
                 rule::quantity_precedence | // 3.7(a)
                 rule::regality_precedence,  // 3.7(b)
};

} // namespace rules

using spanish = basic_rules<rules::spanish>;

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_SPANISH_HPP
