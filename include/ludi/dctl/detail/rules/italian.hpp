//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_ITALIAN_HPP
#define LUDI_DCTL_DETAIL_RULES_ITALIAN_HPP

#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // rule, rules_def

namespace ludi::dctl {

namespace rules {

// https://www.federdama.org/cms/index.php/federazione-1/statuti-e-regolamenti/regolamento-tecnico
// The rules say no to long_ranged_king (1.1.4.8) and backward_pawn_jump (1.1.5.3(a)).
inline constexpr auto italian = rules_def{
        .flags = rule::superior_rank_jump |  // 1.1.5.3(b)
                 rule::quantity_precedence | // 1.1.6.6
                 rule::modality_precedence | // 1.1.6.7
                 rule::regality_precedence | // 1.1.6.8
                 rule::priority_precedence,  // 1.1.6.9
};

} // namespace rules

using italian = basic_rules<rules::italian>;

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_ITALIAN_HPP
