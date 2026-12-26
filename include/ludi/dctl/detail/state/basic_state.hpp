//          Copyright Rein Halbersma 2010-2023.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_STATE_BASIC_STATE_HPP
#define LUDI_DCTL_DETAIL_STATE_BASIC_STATE_HPP

#include <ludi/dctl/detail/board/basic_board.hpp> // basic_board, padding
#include <ludi/dctl/detail/game/setup.hpp>        // setup
#include <ludi/dctl/detail/rules/basic_rules.hpp> // basic_rules
#include <ludi/dctl/detail/rules/rules.hpp>       // contains, rule
#include <ludi/dctl/detail/state/color.hpp>
#include <ludi/dctl/detail/state/most_recently_pushed_king.hpp> // most_recently_pushed_king
#include <ludi/dctl/detail/state/piece.hpp>
#include <ludi/dctl/detail/state/position.hpp>
#include <ludi/dctl/detail/util/type_traits.hpp>             // set_t
#include <ludi/dctl/detail/variant.hpp>                      // variant
#include <xstd/misc/type_traits/conditional_data_member.hpp> // XSTD_NO_UNIQUE_ADDRESS, conditional_data_member_t
#include <cassert>                                           // assert
#include <compare>                                           // strong_ordering
#include <utility>                                           // forward

namespace ludi::dctl {

struct nullmove_t
{};

inline constexpr auto nullmove = nullmove_t{};

namespace detail {

template<class Rules, class Board>
class state
{
        // An orthogonal jump from the edge wraps onto the next row of a board padded by one column, such as the international one.
        static_assert(not Rules::is_orthogonal_jumps or Board::padding_width >= 2);

public:
        // The rules and the board of every variant that has these states.
        static constexpr auto spec = variant{.rules = Rules::spec, .board = Board::spec};

        using rules_type    = Rules;
        using board_type    = Board;
        using position_type = bwk::position<Board>;
        using mask_type     = mask_t<position_type>;
        using set_type      = set_t<mask_type>;

private:
        position_type m_position;

        struct most_recently_pushed_king_tag
        {};

        [[XSTD_NO_UNIQUE_ADDRESS]] xstd::conditional_data_member_t<Rules::is_restricted_king_move, most_recently_pushed_king<Rules, Board>, most_recently_pushed_king_tag> m_mrpk;
        color m_color;

        [[nodiscard]] constexpr auto assert_invariants() const noexcept
        {
                static_assert(true);
        }

        constexpr auto pass_turn() noexcept
        {
                m_color = not m_color;
        }

public:
        state() = default;

        [[nodiscard]] constexpr state(position_type const& p, color c) noexcept
                : m_position(p)
                , m_mrpk()
                , m_color(c)
        {
                assert_invariants();
        }

        [[nodiscard]] constexpr state(position_type const& p, color c, most_recently_pushed_king<Rules, Board> const& k) noexcept
                requires Rules::is_restricted_king_move
                : m_position(p)
                , m_mrpk(k)
                , m_color(c)
        {
                assert_invariants();
        }

        auto operator==(state const&) const -> bool                  = default;
        auto operator<=>(state const&) const -> std::strong_ordering = default;

        [[nodiscard]] static constexpr auto initial(setup const& s) noexcept
                -> state
        {
                auto const separation = s.num_empty_rows + (Board::height % 2);
                return {
                        {mask_type::initial(black_c, separation),
                         mask_type::initial(white_c, separation)},
                        s.first_to_move
                };
        }

        // What an action changes, laid out as a state: the bits that differ between the states before and after it. Any hash
        // that is linear in a state's bits, such as xstd::hash2_zobrist, takes a delta to the change of the hash.
        [[nodiscard]] constexpr auto delta(auto const& a) const noexcept
                -> state
        {
                auto d       = state();
                d.m_position = m_position.delta(m_color, a);
                if constexpr (Rules::is_restricted_king_move) {
                        auto after = m_position;
                        after ^= d.m_position;
                        d.m_mrpk = m_mrpk;
                        d.m_mrpk.make(m_color, a, after);
                        d.m_mrpk ^= m_mrpk;
                }
                d.m_color = static_cast<color>(std::to_underlying(m_color) ^ std::to_underlying(not m_color));
                return d;
        }

        // Makes the action of a delta, or takes it back.
        constexpr auto operator^=(state const& d) noexcept
                -> state&
        {
                m_position ^= d.m_position;
                if constexpr (Rules::is_restricted_king_move) {
                        m_mrpk ^= d.m_mrpk;
                }
                m_color = static_cast<color>(std::to_underlying(m_color) ^ std::to_underlying(d.m_color));
                return *this;
        }

        [[nodiscard]] constexpr auto make(auto const& a) noexcept
        {
                m_position.make(m_color, a);
                if constexpr (Rules::is_restricted_king_move) {
                        m_mrpk.make(m_color, a, m_position);
                }
                pass_turn();
                assert_invariants();
        }

        [[nodiscard]] constexpr auto make(nullmove_t) noexcept
        {
                pass_turn();
                assert_invariants();
        }

        // Takes back a quiet move of the side not to move, whose piece returns to the action's destination. The moves
        // before it are not known, so no king is counted afterwards.
        constexpr auto retract(auto const& a) noexcept
        {
                assert(not a.is_jump() and a.with() == a.into());
                m_position.make(not m_color, a);
                m_mrpk = {};
                pass_turn();
                assert_invariants();
        }

        [[nodiscard]] constexpr auto pieces(auto&&... args) const noexcept
                requires (sizeof...(args) <= 2)
        {
                return m_position.pieces(std::forward<decltype(args)>(args)...);
        }

        [[nodiscard]] constexpr auto num_pieces(auto&&... args) const noexcept
                requires (sizeof...(args) <= 2)
        {
                return m_position.num_pieces(std::forward<decltype(args)>(args)...);
        }

        [[nodiscard]] constexpr auto targets(auto c, auto p) const noexcept
                requires is_integral_constant_v<decltype(c), color> and is_integral_constant_v<decltype(p), piece>
        {
                if constexpr (p == pawn_c and Rules::is_superior_rank_jump) {
                        return pieces(not c, pawn_c);
                } else {
                        return pieces(not c);
                }
        }

        [[nodiscard]] constexpr auto position() const noexcept
                -> position_type const&
        {
                return m_position;
        }

        // The kings a side may move without capturing.
        [[nodiscard]] constexpr auto movable_kings(auto c) const noexcept
        {
                if constexpr (Rules::is_restricted_king_move) {
                        return pieces(c, king_c) - m_mrpk.restricted(c);
                } else {
                        return pieces(c, king_c);
                }
        }

        [[nodiscard]] constexpr auto pushed_king() const noexcept
                -> most_recently_pushed_king<Rules, Board> const&
                requires Rules::is_restricted_king_move
        {
                return m_mrpk;
        }

        [[nodiscard]] constexpr auto to_move() const noexcept
        {
                return m_color;
        }
};

} // namespace detail

// The board of a variant, with the padding that its rules need: an orthogonal jump steps over two columns at a time.
template<variant const& V>
using variant_board = basic_board<V.board, padding(V.board, contains(V.rules.flags, rule::orthogonal_jumps) ? 2 : 1)>;

// The states of a variant, which it shares with every other one that has the same rules and board.
template<variant const& V>
using basic_state = detail::state<basic_rules<V.rules>, variant_board<V>>;

// The state that a game of a variant starts from.
template<variant const& V>
[[nodiscard]] constexpr auto initial_state() noexcept
        -> basic_state<V> // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
{
        return basic_state<V>::initial(V.setup); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
}

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_STATE_BASIC_STATE_HPP
