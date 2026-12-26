//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_FRISIAN_HPP
#define LUDI_DCTL_DETAIL_RULES_FRISIAN_HPP

#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // rule, rules_def

namespace ludi::dctl {

namespace rules {

// https://www.frisiandraughts.com/spagina/104/7/rules-of-the-game.html
// The rules say no to passing_capture (14).
inline constexpr auto frisian = rules_def{
        .flags              = rule::orthogonal_jumps |    // 7 and 9
                              rule::backward_pawn_jump |  // 7
                              rule::long_ranged_king |    // 9
                              rule::totality_precedence | // 11
                              rule::modality_precedence,  // 12
        .max_same_king_move = 3,                          // 17
};

} // namespace rules

using frisian = basic_rules<rules::frisian>;

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_FRISIAN_HPP
