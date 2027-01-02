//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_HOST_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_HOST_HPP

#include <ludi/dctl/detail/state/color.hpp>          // color
#include <ludi/dctl/detail/state/format.hpp>         // IWYU pragma: keep; formatter
#include <ludi/dctl/detail/transition/successor.hpp> // successor
#include <ludi/dctl/detail/ui/dxp/action.hpp>        // to_move
#include <ludi/dctl/detail/ui/dxp/failure.hpp>       // failure_of
#include <ludi/dctl/detail/ui/dxp/message.hpp>       // acceptance_code, back_code, backacc, backreq, color, default_number_of_moves, gameacc, gameend, gamereq, max_number_of_moves, max_thinking_time, message, move, read_message, reason_code, starting_position, stop_code, write_message
#include <ludi/dctl/detail/ui/find_action.hpp>       // find_action
#include <ludi/dctl/detail/ui/hub/bridge.hpp>        // failure, parameter, reply
#include <ludi/dctl/detail/ui/hub/limits.hpp>        // level, read_number
#include <ludi/dctl/detail/ui/hub/match.hpp>         // match
#include <algorithm>                                 // clamp, find_if, min
#include <chrono>                                    // floor, minutes, steady_clock
#include <concepts>                                  // same_as
#include <expected>                                  // expected, unexpected
#include <format>                                    // format
#include <optional>                                  // nullopt, optional
#include <string>                                    // string, to_string
#include <string_view>                               // string_view
#include <type_traits>                               // type_identity
#include <utility>                                   // exchange, move
#include <variant>                                   // visit
#include <vector>                                    // vector

namespace ludi::dctl::dxp {

// What a connection has received, or nothing once it is closed.
struct arrival
{
        std::optional<std::string> text;
};

// What it takes to talk to a program, if something else hears what that says.
template<class T>
concept outlet = requires (T& t, std::string_view text) {
        { t.is_closed() } -> std::same_as<bool>;
        t.send(text);
};

// A program at the other end of a connection, which follows the games that this one asks for. The two have to agree on the
// variant beforehand.
template<outlet Connection>
class host
{
        Connection* m_connection;
        std::string m_name;                      // for a program that speaks Hub
        int m_minutes = 0;                       // of thinking time for a game, or 0 for what is on the clock
        int m_moves   = default_number_of_moves; // of each side, or 0 without a limit

public:
        using event = arrival;

        [[nodiscard]] explicit host(Connection* c, std::string name = "DamExchange engine")
                : m_connection(c)
                , m_name(std::move(name))
        {}

        [[nodiscard]] auto name() const noexcept
                -> std::string_view
        {
                return m_name;
        }

        template<class G>
        [[nodiscard]] static auto plays(std::type_identity<G> /* game */)
                -> bool
        {
                return true;
        }

        [[nodiscard]] auto parameters() const
                -> std::vector<hub::parameter>
        {
                return {
                        {.name = "minutes", .value = std::to_string(m_minutes), .type = "int"},
                        {.name = "moves", .value = std::to_string(m_moves), .type = "int"},
                };
        }

        [[nodiscard]] auto set(std::string_view name, std::string_view value)
                -> bool
        {
                auto const n = hub::read_number<int>(value);
                if (not n or *n < 0) {
                        return false;
                }
                if (name == "minutes") {
                        m_minutes = std::min(*n, static_cast<int>(max_thinking_time.count()));
                } else if (name == "moves") {
                        m_moves = std::min(*n, max_number_of_moves);
                } else {
                        return false;
                }
                return true;
        }

        // The protocol counts the time for a whole game in minutes, and has no increment. A program that has used up its time
        // here still has some on a clock that adds one, but not the other way around.
        [[nodiscard]] auto thinking_time(hub::level const& l) const
                -> std::chrono::minutes
        {
                auto const left = std::chrono::floor<std::chrono::minutes>(l.time.value_or(l.move_time.value_or(max_thinking_time)));
                return std::clamp(m_minutes != 0 ? std::chrono::minutes(m_minutes) : left, std::chrono::minutes(1), std::chrono::minutes(max_thinking_time));
        }

        [[nodiscard]] auto number_of_moves() const
                -> int
        {
                return m_moves;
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

// A game of one variant for a bridge from Hub. That gives a whole position every time, where the follower only wants to hear the
// next move: if there is one that leads from what it knows to the position, and otherwise it is asked for a new game from there.
template<class G, class Host>
class session
{
        using match_type  = hub::match<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using transition  = successor<G::variant>;  // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using state_type  = match_type::state_type;
        using action_type = transition::action_type;
        using clock       = std::chrono::steady_clock;

        enum class phase : unsigned char
        {
                idle,    // there is nothing to wait for
                asking,  // for a game
                urging,  // for a game once more, after it ended one that it may still have been in
                playing, // the follower is to move
                ending,  // the last game, before there can be another one
        };

        Host* m_host;
        phase m_phase = phase::idle;
        std::optional<state_type> m_known;  // what the follower has on its board, while there is a game
        std::optional<state_type> m_target; // where it is to move
        hub::level m_level;
        bool m_has_ended = false; // a game, instead of playing a move from the target
        clock::time_point m_last_answer;

        void ask(state_type const& s, phase p = phase::asking)
        {
                auto const to_move = s.to_move() == dctl::color::white ? color::white : color::black;
                auto const text    = std::format("{:dxp}", s);
                m_known.reset();
                m_phase = p;
                m_host->send(gamereq{
                        .initiator_name      = "Ludi",
                        .follower_color      = to_move,
                        .thinking_time       = m_host->thinking_time(m_level),
                        .number_of_moves     = m_host->number_of_moves(),
                        .start               = starting_position::given,
                        .color_to_move_first = to_move,
                        .position            = text.substr(1),
                });
        }

        void end()
        {
                m_known.reset();
                m_phase = phase::ending;
                m_host->send(gameend{.reason = reason_code::unknown, .stop = stop_code::next_game});
        }

        [[nodiscard]] auto fail(std::string_view reason)
                -> std::optional<hub::reply<action_type>>
        {
                return std::unexpected(hub::failure{.reason = std::string(reason)});
        }

        [[nodiscard]] auto obey(gameacc const& a)
                -> std::optional<hub::reply<action_type>>
        {
                if (m_phase != phase::asking and m_phase != phase::urging) {
                        return std::nullopt;
                }
                if (a.acceptance != acceptance_code::accepted) {
                        // It may still be in a game with someone who has left.
                        if (m_phase == phase::asking and m_target) {
                                m_host->send(gameend{.reason = reason_code::unknown, .stop = stop_code::next_game});
                                ask(*m_target, phase::urging);
                                return std::nullopt;
                        }
                        m_phase = phase::idle;
                        return fail("the other program does not accept the game");
                }
                m_known = m_target;
                m_phase = phase::playing;
                return std::nullopt;
        }

        [[nodiscard]] auto obey(move const& m)
                -> std::optional<hub::reply<action_type>>
        {
                if (m_phase != phase::playing or not m_known) {
                        return std::nullopt;
                }
                auto const a = dctl::detail::find_action(transition::actions(*m_known), m.from_field, m.to_field, m.captured_pieces);
                if (not a) {
                        end();
                        return fail(std::format("illegal move {}", write_message(m)));
                }
                m_known       = transition::result(*m_known, *a);
                m_phase       = phase::idle;
                m_last_answer = clock::now();
                return *a;
        }

        // A follower ends a game that it takes for won, lost or drawn, and one that has gone on for too long. That is up to the
        // other side of the bridge, so it is asked to go on, if only once from the same position.
        [[nodiscard]] auto obey(gameend const& e)
                -> std::optional<hub::reply<action_type>>
        {
                if (m_phase == phase::urging) {
                        return std::nullopt; // the game of someone else
                }
                auto const was_playing = m_phase == phase::playing;
                if (m_phase != phase::ending) {
                        m_host->send(gameend{.reason = reason_code::unknown, .stop = stop_code::next_game});
                }
                m_known.reset();
                m_phase = phase::idle;
                if (was_playing and std::exchange(m_has_ended, true)) {
                        m_target.reset();
                        return std::unexpected(failure_of(e.reason));
                }
                if (m_target) {
                        ask(*m_target);
                }
                return std::nullopt;
        }

        [[nodiscard]] auto obey(backreq const& /* b */)
                -> std::optional<hub::reply<action_type>>
        {
                m_host->send(backacc{.acceptance = back_code::declined});
                return std::nullopt;
        }

        // It is this side that asks for the games.
        [[nodiscard]] auto obey(gamereq const& /* r */)
                -> std::optional<hub::reply<action_type>>
        {
                m_host->send(gameacc{.follower_name = "Ludi", .acceptance = acceptance_code::no_game});
                return std::nullopt;
        }

        [[nodiscard]] auto obey(auto const& /* m */)
                -> std::optional<hub::reply<action_type>>
        {
                return std::nullopt;
        }

public:
        static constexpr auto has_slow_start = false;

        [[nodiscard]] explicit session(Host* h)
                : m_host(h)
        {}

        void new_game()
        {
                m_target.reset();
                if (m_known) {
                        end();
                }
        }

        // Returns why there is no answer to come, if so.
        [[nodiscard]] auto go(match_type const& m, hub::level const& l)
                -> std::expected<void, hub::failure>
        {
                auto const& target = m_target.emplace(m.record.state());
                m_level            = l;
                m_has_ended        = false;
                if (m_host->is_closed()) {
                        return std::unexpected(hub::failure{.reason = "the connection is closed"});
                }
                if (not m_known) {
                        if (m_phase == phase::idle) {
                                ask(target);
                        }
                        return {}; // or it asks once the last game is over
                }
                auto const actions = transition::actions(*m_known);
                auto const it      = std::ranges::find_if(actions, [&](auto const& a) -> bool { return transition::result(*m_known, a) == target; });
                if (it == actions.end()) {
                        end();
                        return {};
                }
                m_host->send(to_move(*it, clock::now() - m_last_answer));
                m_known = target;
                m_phase = phase::playing;
                return {};
        }

        // The protocol has no way to ask for a move at once.
        void stop()
        {}

        [[nodiscard]] auto hear(arrival const& a)
                -> std::optional<hub::reply<action_type>>
        {
                if (not a.text) {
                        m_known.reset();
                        m_phase = phase::idle;
                        return fail("the connection is closed");
                }
                auto const m = read_message(*a.text);
                if (not m) {
                        return std::nullopt;
                }
                auto const result = std::visit([&](auto const& x) -> std::optional<hub::reply<action_type>> { return obey(x); }, *m);
                if (result) {
                        m_target.reset();
                }
                return result;
        }
};

} // namespace ludi::dctl::dxp

#endif // LUDI_DCTL_DETAIL_UI_DXP_HOST_HPP
