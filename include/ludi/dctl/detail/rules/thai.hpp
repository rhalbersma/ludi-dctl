//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_THAI_HPP
#define LUDI_DCTL_DETAIL_RULES_THAI_HPP

#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // rule, rules_def

namespace ludi::dctl {

namespace rules {

inline constexpr auto thai = rules_def{
        .flags   = rule::long_ranged_king | rule::land_behind_piece | rule::passing_capture,
        .jumpsep = '-',
};

} // namespace rules

using thai = basic_rules<rules::thai>;

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_THAI_HPP
