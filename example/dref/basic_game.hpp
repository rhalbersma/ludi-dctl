//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_EXAMPLE_DREF_BASIC_GAME_HPP
#define LUDI_DCTL_EXAMPLE_DREF_BASIC_GAME_HPP

#include "game.hpp"                      // ending, entry, game, location, verdict
#include <ludi/dctl/action.hpp>          // IWYU pragma: keep; formatter
#include <ludi/dctl/game.hpp>            // draw_type, record, terminal, terminal_type, utility
#include <ludi/dctl/state.hpp>           // color, initial_state, state
#include <ludi/dctl/transition.hpp>      // keep_duplicates_tag, successor
#include <ludi/dctl/ui/hub.hpp>          // read_action
#include <ludi/dctl/ui/pdn.hpp>          // game_type, read, read_action, write_action
#include <ludi/dctl/variant.hpp>         // variant
#include <ludi/geom/labels/numeric.hpp>  // from_numeric, to_numeric
#include <ludi/geom/point.hpp>           // point
#include <ludi/tree/algorithm/perft.hpp> // perft
#include <algorithm>                     // count, find
#include <cstddef>                       // size_t
#include <format>                        // format
#include <memory>                        // make_unique, unique_ptr
#include <optional>                      // nullopt, optional
#include <ranges>                        // begin, distance, iota
#include <string>                        // string
#include <string_view>                   // string_view
#include <utility>                       // declval, move
#include <vector>                        // vector

namespace dref {

namespace dctl = ludi::dctl;

// NOLINTBEGIN(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
template<dctl::variant const& V>
class basic_game : public game
{
        using state_type  = dctl::state<V>;
        using transition  = dctl::successor<V>;
        using record_type = dctl::record<state_type>;
        using action_list = decltype(transition::actions(std::declval<state_type const&>()));

        struct ply
        {
                std::string text; // as Hub writes the move
                state_type state; // that it led to
        };

        record_type m_record;
        state_type m_start;
        std::vector<ply> m_plies;
        action_list m_actions;

public:
        basic_game()
                : basic_game(dctl::initial_state<V>())
        {}

        explicit basic_game(state_type const& s)
                : m_record(s, V.draws)
                , m_start(s)
                , m_actions(transition::actions(s))
        {}

        [[nodiscard]] auto clone() const
                -> std::unique_ptr<game> override
        {
                return std::make_unique<basic_game>(*this);
        }

        [[nodiscard]] auto set_fen(std::string_view fen)
                -> bool override
        {
                // Which the reader takes for an empty board.
                if (fen.empty()) {
                        return false;
                }
                try {
                        *this = basic_game(dctl::pdn::read<V>()(fen));
                } catch (...) {
                        return false;
                }
                return true;
        }

        [[nodiscard]] auto fen() const
                -> std::string override
        {
                return std::format("{:fen}", state());
        }

        [[nodiscard]] auto squares() const
                -> std::string override
        {
                return std::format("{:hub}", state());
        }

        [[nodiscard]] auto hub_position() const
                -> std::string override
        {
                auto first = m_plies.size() - static_cast<std::size_t>(m_record.reversible_moves());
                // A position does not say how often a king has moved in a row, as Frisian counts it: start from one where none has.
                while (first > 0 and is_counting(state_after(first))) {
                        --first;
                }
                auto result = std::format("pos={:hub}", state_after(first));
                for (auto const i : std::views::iota(first, m_plies.size())) {
                        result += (i == first ? " moves=\"" : " ") + m_plies[i].text;
                }
                return result + (first < m_plies.size() ? "\"" : "");
        }

        [[nodiscard]] auto num_moves() const
                -> int override
        {
                return static_cast<int>(m_actions.size());
        }

        [[nodiscard]] auto from(int move) const
                -> int override
        {
                return number(action(move).from());
        }

        [[nodiscard]] auto dest(int move) const
                -> int override
        {
                return number(action(move).dest());
        }

        [[nodiscard]] auto hub(int move) const
                -> std::string override
        {
                return std::format("{:hub}", action(move));
        }

        [[nodiscard]] auto pdn(int move) const
                -> std::string override
        {
                return dctl::pdn::write_action<V>(state(), action(move));
        }

        [[nodiscard]] auto find(std::string_view text) const
                -> std::optional<int> override
        {
                if (auto const a = dctl::hub::read_action(m_actions, text)) {
                        return index(*a);
                }
                if (auto const a = dctl::pdn::read_action<V>(state(), text)) {
                        return index(*a);
                }
                return std::nullopt;
        }

        void make(int move) override
        {
                // What may throw goes first, so that a failure changes nothing.
                auto text   = hub(move);
                auto record = m_record;
                record.make(transition(), action(move));
                auto actions = transition::actions(record.state());
                m_plies.push_back({.text = std::move(text), .state = record.state()});
                m_record  = std::move(record);
                m_actions = std::move(actions);
        }

        [[nodiscard]] auto undo()
                -> bool override
        {
                if (m_plies.empty()) {
                        return false;
                }
                m_actions = transition::actions(state_after(m_plies.size() - 1));
                m_record.undo();
                m_plies.pop_back();
                return true;
        }

        [[nodiscard]] auto perft(int move, int depth, bool every_order) const
                -> long long override
        {
                using every_successor = dctl::successor<V, dctl::keep_duplicates_tag>;

                auto const& a    = action(move);
                auto const child = transition::result(state(), a);
                auto const plies = static_cast<std::size_t>(depth) - 1;
                if (not every_order) {
                        return static_cast<long long>(ludi::tree::perft(transition(), child, plies));
                }
                auto const orders = std::ranges::count(every_successor::actions(state()), a);
                return static_cast<long long>(orders) * static_cast<long long>(ludi::tree::perft(every_successor(), child, plies));
        }

        [[nodiscard]] auto judge() const
                -> ending override
        {
                // The goals go before the draws.
                if (auto const end = dctl::terminal<V.goals>()(transition(), state())) {
                        auto const value  = dctl::utility<V.goals>()(*end, state(), dctl::color::white);
                        auto const result = value > 0 ? verdict::white : verdict::black;
                        return {result, *end == dctl::terminal_type::first_king ? "the first king" : "no moves left"};
                }
                if (auto const draw = m_record.draw(transition())) {
                        return {verdict::draw, reason(*draw)};
                }
                return {};
        }

private:
        [[nodiscard]] auto state() const
                -> state_type const&
        {
                return m_record.state();
        }

        [[nodiscard]] auto state_after(std::size_t plies) const
                -> state_type
        {
                return plies == 0 ? m_start : m_plies[plies - 1].state;
        }

        [[nodiscard]] auto action(int move) const
                -> auto const&
        {
                return m_actions[static_cast<std::size_t>(move)];
        }

        // As the rules number it.
        [[nodiscard]] static auto number(auto sq)
                -> int
        {
                return static_cast<int>(ludi::geom::to_numeric(V.board, static_cast<ludi::geom::point>(sq)));
        }

        // Of an action that is legal.
        [[nodiscard]] auto index(auto const& a) const
                -> int
        {
                return static_cast<int>(std::ranges::distance(std::ranges::begin(m_actions), std::ranges::find(m_actions, a)));
        }

        [[nodiscard]] static auto is_counting(state_type const& s)
                -> bool
        {
                return s != state_type(s.position(), s.to_move());
        }

        [[nodiscard]] auto reason(dctl::draw_type d) const
                -> std::string
        {
                switch (d) {
                        case dctl::draw_type::repetition:
                                return std::format("{}-fold repetition", V.draws.max_repetitions);
                        case dctl::draw_type::no_progress:
                                return std::format("{} plies without progress", m_record.reversible_moves());
                        case dctl::draw_type::lone_kings:
                                return "one king each";
                        case dctl::draw_type::endgame_limit:
                                return "the limit of this endgame";
                        case dctl::draw_type::balance_limit:
                        default:
                                return "the limit without captures and promotions";
                }
        }
};

// Every variant has two more goals: to lose all pieces, without the draws against a lone king, and to get the first king,
// which cannot end in a draw.
template<dctl::variant const& V>
inline constexpr auto giveaway = (V - dctl::endgames) | dctl::goals::misere;

template<dctl::variant const& V>
inline constexpr auto breakthrough = V | dctl::goals::first_king | dctl::draws::none;

// The entry of a variant, by its name here, the one that Hub has for it if that is another, and any other name.
template<dctl::variant const& V>
[[nodiscard]] constexpr auto make_entry(std::string_view name, std::string_view hub_name = {}, std::string_view alias = {})
        -> entry
{
        constexpr auto bounds = V.board.region.bounding_rect();
        return {
                .name        = name,
                .hub_name    = hub_name.empty() ? name : hub_name,
                .alias       = alias,
                .width       = bounds.width(),
                .height      = bounds.height(),
                .num_squares = bounds.width() * bounds.height() / 2,
                .game_type   = [] -> std::string { return dctl::pdn::game_type(V).value_or(""); },
                .locate      = [](int square) -> location {
                        auto const p = ludi::geom::from_numeric(V.board, static_cast<std::size_t>(square));
                        return {.column = static_cast<int>(p.file), .row = static_cast<int>(p.rank)};
                },
                .create = [] -> std::unique_ptr<game> { return std::make_unique<basic_game<V>>(); },
        };
}

// NOLINTEND(readability-redundant-parentheses)

} // namespace dref

#endif // LUDI_DCTL_EXAMPLE_DREF_BASIC_GAME_HPP
