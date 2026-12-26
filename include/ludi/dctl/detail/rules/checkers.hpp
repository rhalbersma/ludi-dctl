//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_CHECKERS_HPP
#define LUDI_DCTL_DETAIL_RULES_CHECKERS_HPP

#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // rules_def

namespace ludi::dctl {

namespace rules {

// http://www.usacheckers.com/rulesofcheckers.php
// The rules say no to algebraic_notation (1.5), long_ranged_king (1.17), backward_pawn_jump and superior_rank_jump (1.18),
// passing_capture and passing_promotion (1.19) and any precedence (1.20).
inline constexpr auto checkers = rules_def{};

} // namespace rules

using checkers = basic_rules<rules::checkers>;

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_CHECKERS_HPP
