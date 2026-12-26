//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_RULES_BASIC_RULES_HPP
#define LUDI_DCTL_DETAIL_RULES_BASIC_RULES_HPP

#include <ludi/dctl/detail/board/direction.hpp>  // compass, compass_set
#include <ludi/dctl/detail/rules/rules.hpp>      // rule, rules_def
#include <ludi/dctl/detail/util/type_traits.hpp> // board_t
#include <algorithm>                             // find
#include <cstdint>                               // uint8_t
#include <iterator>                              // distance
#include <tuple>                                 // make_tuple, tuple, tuple_cat
#include <type_traits>                           // decay_t

namespace ludi::dctl {

enum class notation : std::uint8_t
{
        /* zero is reserved */
        algebraic = 1,
        numeric   = 2,
};

// The value a criterion takes for a capture.
template<rule C>
[[nodiscard]] constexpr auto precedence_value(auto const& a)
{
        using enum rule;
        if constexpr (C == quantity_precedence) {
                return a.num_captured_pieces();
        } else if constexpr (C == regality_precedence) {
                return a.num_captured_kings();
        } else if constexpr (C == modality_precedence) {
                return a.is_with_king();
        } else if constexpr (C == priority_precedence) {
                // The piece order holds whether the n-th captured piece is a king, and compares lexicographically: the king
                // captured soonest weighs most.
                return a.piece_order();
        } else if constexpr (C == totality_precedence) {
                constexpr auto max_captured_pieces = board_t<std::decay_t<decltype(a)>>::squares(); // more than any count of captured kings
                auto const num_captured_kings      = a.num_captured_kings();
                return ((a.num_captured_pieces() + num_captured_kings) * max_captured_pieces) - num_captured_kings;
        } else {
                static_assert(C == rapidity_precedence);
                // How far the first captured king is from the end of the piece order: the sooner the more, none for no king.
                auto const& order = a.piece_order();
                return std::ranges::distance(std::ranges::find(order, true), order.end());
        }
}

// The value in a tuple, which is empty where the rules do not have the criterion.
template<rule C, bool HasCriterion>
[[nodiscard]] constexpr auto precedence_term(auto const& a [[maybe_unused]])
{
        if constexpr (HasCriterion) {
                return std::make_tuple(precedence_value<C>(a));
        } else {
                return std::tuple<>{};
        }
}

// The key by which a capture takes precedence over another: the values of the criteria that the rules have, the greater
// winning.
template<rule Flags>
struct precedence_key
{
        [[nodiscard]] constexpr auto operator()(auto const& a) const
        {
                using enum rule;
                return std::tuple_cat(
                        precedence_term<quantity_precedence, contains(Flags, quantity_precedence)>(a),
                        precedence_term<totality_precedence, contains(Flags, totality_precedence)>(a),
                        precedence_term<modality_precedence, contains(Flags, modality_precedence)>(a),
                        precedence_term<regality_precedence, contains(Flags, regality_precedence)>(a),
                        precedence_term<priority_precedence, contains(Flags, priority_precedence)>(a),
                        precedence_term<rapidity_precedence, contains(Flags, rapidity_precedence)>(a)
                );
        }
};

// The rules a variant states, with the properties the move generator derives from them.
template<rules_def R>
struct basic_rules
{
        static constexpr auto spec = R;

        static constexpr auto is_long_ranged_king = contains(R.flags, rule::long_ranged_king);
        static constexpr auto is_orthogonal_jumps = contains(R.flags, rule::orthogonal_jumps);
        static constexpr auto max_same_king_move  = R.max_same_king_move;

        static constexpr auto is_backward_pawn_jump = contains(R.flags, rule::backward_pawn_jump);
        static constexpr auto is_superior_rank_jump = contains(R.flags, rule::superior_rank_jump);
        static constexpr auto is_land_behind_piece  = contains(R.flags, rule::land_behind_piece);
        static constexpr auto is_halt_behind_king   = contains(R.flags, rule::halt_behind_king);
        static constexpr auto is_occupied_origin    = contains(R.flags, rule::occupied_origin);
        static constexpr auto is_passing_capture    = contains(R.flags, rule::passing_capture);
        static constexpr auto is_passing_promotion  = contains(R.flags, rule::passing_promotion);
        // Whether the rules have each criterion.
        static constexpr auto is_quantity_precedence = contains(R.flags, rule::quantity_precedence);
        static constexpr auto is_regality_precedence = contains(R.flags, rule::regality_precedence);
        static constexpr auto is_modality_precedence = contains(R.flags, rule::modality_precedence);
        static constexpr auto is_priority_precedence = contains(R.flags, rule::priority_precedence);
        static constexpr auto is_totality_precedence = contains(R.flags, rule::totality_precedence);
        static constexpr auto is_rapidity_precedence = contains(R.flags, rule::rapidity_precedence);

        // What a capture tracks for its criteria: how many kings it takes, and in which order.
        static constexpr auto tracks_num_captured_kings = is_regality_precedence or is_totality_precedence;
        static constexpr auto tracks_piece_order        = is_priority_precedence or is_rapidity_precedence;

        static constexpr auto is_algebraic_notation = contains(R.flags, rule::algebraic_notation);
        static constexpr auto pushsep               = R.pushsep;
        static constexpr auto jumpsep               = R.jumpsep;

        static constexpr auto notation = is_algebraic_notation ? notation::algebraic : notation::numeric;

        static constexpr auto is_restricted_king_move = R.max_same_king_move != 0;

        static constexpr auto is_reverse_king_jump = is_long_ranged_king and is_passing_capture;

        static constexpr auto large_jump =
                ((is_orthogonal_jumps and is_backward_pawn_jump) or
                 (is_orthogonal_jumps and is_reverse_king_jump) or
                 (is_reverse_king_jump and is_backward_pawn_jump))
                        ? 3
                        : 4;

        static constexpr auto is_unambiguous_pawn_jump =
                not(is_backward_pawn_jump or is_passing_promotion or (is_orthogonal_jumps and is_reverse_king_jump));

        static constexpr auto is_trivial_precedence = not(is_quantity_precedence or is_regality_precedence or is_modality_precedence or is_priority_precedence or is_totality_precedence or is_rapidity_precedence);

        static constexpr auto precedence = precedence_key<R.flags>{};

        static constexpr auto pawn_move_directions = compass_set{compass::NE, compass::NW};

        static constexpr auto pawn_jump_directions =
                is_orthogonal_jumps     ? compass_set{compass::E, compass::NE, compass::N, compass::NW, compass::W, compass::SW, compass::S, compass::SE}
                : is_backward_pawn_jump ? compass_set{compass::NE, compass::NW, compass::SW, compass::SE}
                                        : compass_set{compass::NE, compass::NW};

        static constexpr auto king_move_directions = compass_set{compass::NE, compass::NW, compass::SW, compass::SE};

        static constexpr auto king_jump_directions =
                is_orthogonal_jumps ? compass_set{compass::E, compass::NE, compass::N, compass::NW, compass::W, compass::SW, compass::S, compass::SE}
                                    : compass_set{compass::NE, compass::NW, compass::SW, compass::SE};
};

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_RULES_BASIC_RULES_HPP
