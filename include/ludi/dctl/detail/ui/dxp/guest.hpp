//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_GUEST_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_GUEST_HPP

#include <ludi/dctl/detail/state/color.hpp>          // color
#include <ludi/dctl/detail/state/format.hpp>         // IWYU pragma: keep; formatter
#include <ludi/dctl/detail/state/state.hpp>          // initial_state
#include <ludi/dctl/detail/transition/successor.hpp> // successor
#include <ludi/dctl/detail/ui/dxp/action.hpp>        // to_move
#include <ludi/dctl/detail/ui/dxp/host.hpp>          // arrival, outlet
#include <ludi/dctl/detail/ui/dxp/message.hpp>       // acceptance_code, back_code, backacc, backreq, color, gameacc, gameend, gamereq, message, move, read_message, reason_code, starting_position, stop_code, write_message
#include <ludi/dctl/detail/ui/find_action.hpp>       // find_action
#include <ludi/dctl/detail/ui/hub/bridge.hpp>        // parameter, reply
#include <ludi/dctl/detail/ui/hub/limits.hpp>        // level
#include <ludi/dctl/detail/ui/hub/match.hpp>         // match
#include <ludi/dctl/detail/ui/squares.hpp>           // dxp_token_set, read_squares
#include <algorithm>                                 // find_if
#include <chrono>                                    // steady_clock
#include <expected>                                  // unexpected
#include <format>                                    // format
#include <optional>                                  // nullopt, optional
#include <string>                                    // string
#include <string_view>                               // string_view
#include <type_traits>                               // type_identity
#include <utility>                                   // exchange, to_underlying
#include <variant>                                   // visit
#include <vector>                                    // vector

namespace ludi::dctl::dxp {

// A program at the other end of a connection, which asks for the games itself. So it is that program that has settings for them.
// The two have to agree on the variant beforehand.
template<outlet Connection>
class guest
{
        Connection* m_connection;

public:
        using event = arrival;

        [[nodiscard]] explicit guest(Connection* c)
                : m_connection(c)
        {}

        [[nodiscard]] static auto name() noexcept
                -> std::string_view
        {
                return "DamExchange engine";
        }

        template<class G>
        [[nodiscard]] static auto plays(std::type_identity<G> /* game */)
                -> bool
        {
                return true;
        }

        [[nodiscard]] static auto parameters()
                -> std::vector<hub::parameter>
        {
                return {};
        }

        [[nodiscard]] static auto set(std::string_view /* name */, std::string_view /* value */) noexcept
                -> bool
        {
                return false;
        }

        // Whether the other program is gone.
        [[nodiscard]] auto is_closed() const
                -> bool
        {
                return m_connection->is_closed();
        }

        void send(message const& m)
        {
                m_connection->send(write_message(m));
        }
};

// A game of one variant for a bridge from Hub, with a program that has to ask for the same game: with the same start, or the one
// before the last move, and with the same colors.
template<class G, class Guest>
class guest_session
{
        using match_type  = hub::match<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using transition  = successor<G::variant>;  // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using state_type  = match_type::state_type;
        using action_type = transition::action_type;
        using answer_type = std::optional<hub::reply<action_type>>;
        using clock       = std::chrono::steady_clock;

        Guest* m_guest;
        std::optional<gamereq> m_request;   // without an answer yet
        std::optional<state_type> m_known;  // what the other program has on its board, while there is a game
        std::optional<state_type> m_target; // where it is to move, while it is asked for that
        std::optional<reason_code> m_left;  // the game, before the other side of the bridge has
        clock::time_point m_last_answer = clock::now();

        void send_end()
        {
                m_guest->send(gameend{.reason = reason_code::unknown, .stop = stop_code::next_game});
        }

        [[nodiscard]] static auto fail(std::string_view reason)
                -> answer_type
        {
                return std::unexpected(std::string(reason));
        }

        // Where the other program wants to start, or nothing if that is no position.
        [[nodiscard]] static auto start_of(gamereq const& r)
                -> std::optional<state_type>
        {
                if (r.start == starting_position::normal) {
                        return initial_state<G::variant>(); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                }
                return dctl::detail::read_squares<G::variant, dctl::detail::dxp_token_set>(std::to_underlying(r.color_to_move_first) + r.position); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        }

        // The action that leads from one state to another.
        [[nodiscard]] static auto action_between(state_type const& from, state_type const& to)
                -> std::optional<action_type>
        {
                auto const actions = transition::actions(from);
                auto const it      = std::ranges::find_if(actions, [&](auto const& a) -> bool { return transition::result(from, a) == to; });
                return it != actions.end() ? std::optional(*it) : std::nullopt;
        }

        // Tells the other program the last action before the target.
        void tell(action_type const& a, state_type const& target)
        {
                m_guest->send(to_move(a, clock::now() - m_last_answer));
                m_known = target;
        }

        // Accepts the game that the other program asks for, if it is the one that has come to the target.
        [[nodiscard]] auto accept(gamereq const& r, state_type const& target)
                -> std::expected<void, std::string>
        {
                auto const answer = [&](acceptance_code c) -> void { m_guest->send(gameacc{.follower_name = "Ludi", .acceptance = c}); };
                auto const refuse = [&](std::string_view reason) -> std::unexpected<std::string> {
                        answer(acceptance_code::not_this_game);
                        return std::unexpected(std::format("the other program {}", reason));
                };
                auto const start = start_of(r);
                if (not start) {
                        return refuse("asks for a game from a position that is not one");
                }
                auto const action = action_between(*start, target);
                if (*start != target and not action) {
                        return refuse(std::format("asks for a game from another position: {:fen}", *start));
                }
                if ((r.follower_color == color::white) == (target.to_move() == dctl::color::white)) {
                        return refuse(std::format("asks for a game with {}", r.follower_color == color::white ? "black" : "white"));
                }
                answer(acceptance_code::accepted);
                m_last_answer = clock::now();
                m_known       = target;
                if (*start != target) {
                        tell(*action, target);
                }
                return {};
        }

        [[nodiscard]] auto obey(gamereq const& r)
                -> answer_type
        {
                m_known.reset();
                if (not m_target) {
                        m_request = r;
                } else if (auto const accepted = accept(r, *m_target); not accepted) {
                        return fail(accepted.error());
                }
                return std::nullopt;
        }

        [[nodiscard]] auto obey(move const& m)
                -> answer_type
        {
                if (not m_known or not m_target) {
                        return std::nullopt;
                }
                auto const a = dctl::detail::find_action(transition::actions(*m_known), m.from_field, m.to_field, m.captured_pieces);
                if (not a) {
                        leave();
                        return fail(std::format("illegal move {}", write_message(m)));
                }
                m_known       = transition::result(*m_known, *a);
                m_last_answer = clock::now();
                return *a;
        }

        [[nodiscard]] static auto text_of(reason_code r)
                -> std::string_view
        {
                switch (r) {
                        case reason_code::i_give_up:
                                return "the other program gives up";
                        case reason_code::draw:
                                return "the other program ends the game as a draw";
                        case reason_code::i_win:
                                return "the other program ends the game as won";
                        case reason_code::unknown:
                        default:
                                return "the other program ends the game";
                }
        }

        // The other program ends a game that it takes for won, lost or drawn. Hub has no way to say which, but for the text.
        [[nodiscard]] auto obey(gameend const& e)
                -> answer_type
        {
                if (not m_known) {
                        return std::nullopt; // that confirms the end
                }
                leave();
                if (m_target) {
                        return fail(text_of(e.reason));
                }
                m_left = e.reason;
                return std::nullopt;
        }

        [[nodiscard]] auto obey(backreq const& /* b */)
                -> answer_type
        {
                m_guest->send(backacc{.acceptance = back_code::declined});
                return std::nullopt;
        }

        [[nodiscard]] static auto obey(auto const& /* m */)
                -> answer_type
        {
                return std::nullopt;
        }

        void leave()
        {
                m_known.reset();
                send_end();
        }

public:
        static constexpr auto has_slow_start = false;

        [[nodiscard]] explicit guest_session(Guest* g)
                : m_guest(g)
        {}

        void new_game()
        {
                m_target.reset();
                m_left.reset();
                if (m_known) {
                        leave();
                }
        }

        // Returns why there is no answer to come, if so.
        [[nodiscard]] auto go(match_type const& m, hub::level const& /* l */)
                -> std::expected<void, std::string>
        {
                if (m_guest->is_closed()) {
                        return std::unexpected("the connection is closed");
                }
                if (m_left) {
                        return std::unexpected(std::string(text_of(*m_left)));
                }
                auto const target = m.record.state();
                if (auto const a = m_known ? action_between(*m_known, target) : std::nullopt; a) {
                        tell(*a, target);
                } else if (m_known) {
                        leave(); // and there is another game to wait for
                }
                if (auto const r = std::exchange(m_request, std::nullopt); r and not m_known) {
                        if (auto accepted = accept(*r, target); not accepted) {
                                return accepted;
                        }
                }
                m_target = target;
                return {};
        }

        // The protocol has no way to ask for a move at once.
        void stop()
        {}

        [[nodiscard]] auto hear(arrival const& a)
                -> answer_type
        {
                auto result = answer_type();
                if (not a.text) {
                        m_known.reset();
                        result = fail("the connection is closed");
                } else if (auto const m = read_message(*a.text); m) {
                        result = std::visit([&](auto const& x) -> answer_type { return obey(x); }, *m);
                }
                if (result) {
                        m_target.reset();
                }
                return result;
        }
};

} // namespace ludi::dctl::dxp

#endif // LUDI_DCTL_DETAIL_UI_DXP_GUEST_HPP
