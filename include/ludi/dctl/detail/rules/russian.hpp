//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_RUSSIAN_HPP
#define LUDI_DCTL_DETAIL_RULES_RUSSIAN_HPP

#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // rule, rules_def

namespace ludi::dctl {

namespace rules {

// https://www.fmjd.org/downloads/64cb/Official_Rules_of_the_game_in_64_classic_draughts.pdf
// The rules say no to passing_capture (4.11) and any precedence (4.13).
inline constexpr auto russian = rules_def{
        .flags   = rule::long_ranged_king |   // 3.8 and 4.3
                   rule::backward_pawn_jump | // 4.1
                   rule::passing_promotion |  // 4.14
                   rule::algebraic_notation,  // 9.3
        .jumpsep = ':',                       // 9.5.3
};

} // namespace rules

using russian = basic_rules<rules::russian>;

using shashki = russian;

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_RUSSIAN_HPP
