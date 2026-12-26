//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_CB_ROUTES_HPP
#define LUDI_DCTL_DETAIL_UI_CB_ROUTES_HPP

#include <ludi/dctl/detail/action/basic_action.hpp>        // basic_action
#include <ludi/dctl/detail/rules/type_traits.hpp>          // keep_duplicates_tag
#include <ludi/dctl/detail/state/color.hpp>                // black_c, color, color_, white_c
#include <ludi/dctl/detail/state/piece.hpp>                // piece
#include <ludi/dctl/detail/transition/basic_successor.hpp> // successor
#include <ludi/dctl/detail/transition/builder.hpp>         // builder
#include <ludi/dctl/detail/transition/king_jumps.hpp>      // king_jumps
#include <ludi/dctl/detail/transition/pawn_jumps.hpp>      // pawn_jumps
#include <ludi/dctl/detail/util/type_traits.hpp>           // board_t, rules_t, square_t
#include <cstddef>                                         // size_t
#include <vector>                                          // vector

namespace ludi::dctl::cb {

// An action with the squares of the pieces that it captures in the order in which it does so. An action itself has them as a
// set, and several routes may lead to the same one.
template<class Action>
struct route
{
        Action action;
        std::vector<square_t<Action>> captured;
};

namespace detail {

// Builds captures as the move generator has it, and remembers the order of each one that is kept.
template<class Side, class State, class Action>
class tracer : public dctl::detail::builder<Side, keep_duplicates_tag, State, std::vector<Action>>
{
        using base = dctl::detail::builder<Side, keep_duplicates_tag, State, std::vector<Action>>;

        std::vector<Action>* m_actions;
        std::vector<route<Action>>* m_routes;
        std::vector<square_t<Action>> m_captured;

        // A capture that takes precedence over those before has the builder start its list again.
        void remember()
        {
                if (m_actions->size() == m_routes->size()) {
                        if (m_actions->size() != 1 or m_actions->back() == m_routes->back().action) {
                                return;
                        }
                }
                m_routes->resize(m_actions->size() - 1);
                m_routes->push_back({.action = m_actions->back(), .captured = m_captured});
        }

public:
        using square_type = base::square_type;

        tracer(State const& s, std::vector<Action>& actions, std::vector<route<Action>>& routes)
                : base(s, actions)
                , m_actions(&actions)
                , m_routes(&routes)
        {}

        void capture(square_type sq)
        {
                base::capture(sq);
                m_captured.push_back(sq);
        }

        void release(square_type sq)
        {
                m_captured.pop_back();
                base::release(sq);
        }

        void finalize(square_type sq, piece p)
        {
                base::finalize(sq, p);
                remember();
        }

        void finalize(square_type sq)
        {
                base::finalize(sq);
                remember();
        }
};

} // namespace detail

// Every route of every action of a state.
template<class State>
[[nodiscard]] auto routes(State const& s)
{
        using rules_type  = rules_t<State>;
        using board_type  = board_t<State>;
        using action_type = basic_action<rules_type, board_type>;

        auto actions        = std::vector<action_type>();
        auto result         = std::vector<route<action_type>>();
        auto const generate = [&]<color Side>(color_<Side>) -> void {
                auto t = detail::tracer<color_<Side>, State, action_type>(s, actions, result);
                dctl::detail::king_jumps<rules_type, board_type, color_<Side>>::generate(t);
                dctl::detail::pawn_jumps<rules_type, board_type, color_<Side>>::generate(t);
        };
        if (s.to_move() == color::black) {
                generate(black_c);
        } else {
                generate(white_c);
        }
        if (result.empty()) {
                for (auto const& a : dctl::detail::successor<State, keep_duplicates_tag>::actions(s)) {
                        result.push_back({.action = a, .captured = {}});
                }
        }
        return result;
}

} // namespace ludi::dctl::cb

#endif // LUDI_DCTL_DETAIL_UI_CB_ROUTES_HPP
