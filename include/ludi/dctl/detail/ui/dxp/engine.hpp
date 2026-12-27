//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_ENGINE_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_ENGINE_HPP

#include <ludi/dctl/detail/game/record.hpp>                // record
#include <ludi/dctl/detail/game/setup.hpp>                 // setup
#include <ludi/dctl/detail/game/terminal.hpp>              // terminal
#include <ludi/dctl/detail/game/utility.hpp>               // utility
#include <ludi/dctl/detail/search/iteration.hpp>           // iteration
#include <ludi/dctl/detail/search/limits.hpp>              // limits
#include <ludi/dctl/detail/search/search_thread.hpp>       // search_thread
#include <ludi/dctl/detail/search/table.hpp>               // num_sets
#include <ludi/dctl/detail/state/basic_state.hpp>          // basic_state, initial_state
#include <ludi/dctl/detail/state/format.hpp>               // IWYU pragma: keep; formatter
#include <ludi/dctl/detail/state/color.hpp>                // color
#include <ludi/dctl/detail/transition/basic_successor.hpp> // basic_successor
#include <ludi/dctl/detail/ui/dxp/action.hpp>              // to_move
#include <ludi/dctl/detail/ui/dxp/connection.hpp>          // connection
#include <ludi/dctl/detail/ui/dxp/message.hpp>             // acceptance_code, back_code, backacc, backreq, chat, color, gameacc, gameend, gamereq, message, move, protocol_version, read_message, reason_code, starting_position, stop_code, write_message
#include <ludi/dctl/detail/ui/find_action.hpp>             // find_action
#include <ludi/dctl/detail/ui/hub/limits.hpp>              // time_per_action
#include <ludi/dctl/detail/ui/squares.hpp>                 // dxp_token_set, read_squares
#include <ludi/dctl/detail/variant.hpp>                    // variant
#include <chrono>                                          // duration_cast, milliseconds, minutes, steady_clock
#include <cstddef>                                         // size_t
#include <cstdint>                                         // uint64_t
#include <format>                                          // format
#include <functional>                                      // function
#include <optional>                                        // nullopt, optional
#include <string>                                          // string
#include <string_view>                                     // string_view
#include <utility>                                         // cmp_greater_equal, exchange, move, to_underlying
#include <variant>                                         // get_if, holds_alternative
#include <vector>                                          // vector

namespace ludi::dctl::dxp {

inline constexpr auto default_num_actions = 75;

// The games that an initiator asks for.
template<class State>
struct match
{
        int num_games = 1;
        std::chrono::minutes time{3};           // for each side, for a whole game
        int num_actions  = default_num_actions; // of each side, or 0 without a limit
        dctl::color side = dctl::color::white;  // that the initiator has in the first game, and in every other one after that

        // Where the games start, each for two of them with the colors changed, and over again when they run out. Without any, it
        // is the start of the variant.
        std::vector<State> openings = {}; // NOLINT(readability-redundant-member-init)
};

// How the games went for this side.
struct tally
{
        int wins       = 0;
        int draws      = 0;
        int losses     = 0;
        int unfinished = 0;

        [[nodiscard]] friend auto operator==(tally const&, tally const&) -> bool = default;
};

// A game that is over.
template<class State, class Action>
struct played_game
{
        State start;
        std::vector<Action> actions;
        dctl::color side;         // that this program had
        std::string other_name;   // of the other program
        std::optional<int> value; // to this side: +1, 0 or -1, or nullopt where the game is not finished
};

// Plays games of one variant with another program, over version 1 of the DamExchange protocol, as the one that asks for them or
// as the one that follows. The two have to agree on the variant beforehand, as no message says which it is. On boards other than
// that of 10x10, a position has as many squares as the board.
template<variant const& V, connection Connection>
class engine
{
        using clock       = std::chrono::steady_clock;
        using state_type  = basic_state<V>;     // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using transition  = basic_successor<V>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using action_type = transition::action_type;

public:
        using game_type = played_game<state_type, action_type>;

private:
        Connection* m_connection;
        std::string m_name;
        std::function<void(std::string_view)> m_log;
        bool m_can_ponder;
        std::optional<message> m_pending; // one that is for whatever comes after the present game

        // The game: where it started, what was played since then, and what it has come to for this side, as far as that is certain.
        state_type m_start;
        record<state_type> m_game;
        std::vector<action_type> m_actions;
        std::optional<reason_code> m_verdict;
        dctl::color m_side = dctl::color::white;
        int m_max_plies    = 0; // or no limit
        std::chrono::milliseconds m_left{};

        tally m_tally;
        std::string m_other_name;
        std::function<void(game_type const&)> m_on_game;

        // Has its own thread, which sends the action that it finds, and leaves it here with the time it took. This thread looks at
        // them only when that search is over.
        std::optional<action_type> m_answer;
        clock::duration m_elapsed{};
        search_thread<state_type, V.goals> m_search; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        void send(message const& m)
        {
                m_connection->send(write_message(m));
        }

        // The next message, or nullopt once there are no more. A chat is not one of them, as it is only heard. One that cannot be read is
        // taken for an empty move, as it only matters where a move was to come, and the rules do not allow that one.
        [[nodiscard]] auto receive()
                -> std::optional<message>
        {
                if (m_pending) {
                        return std::exchange(m_pending, std::nullopt);
                }
                while (auto const text = m_connection->receive()) {
                        auto m              = read(*text);
                        auto const* const c = std::get_if<chat>(&m);
                        if (c == nullptr) {
                                return m;
                        }
                        m_log(c->text);
                }
                return std::nullopt;
        }

        [[nodiscard]] auto read(std::string_view text)
                -> message
        {
                if (auto const m = read_message(text); m) {
                        return *m;
                }
                m_log(std::format("unreadable message: {}", text));
                return move();
        }

        [[nodiscard]] auto is_own_turn() const
                -> bool
        {
                return m_game.state().to_move() == m_side;
        }

        // What a game has come to for this side. The goals go before the draws.
        [[nodiscard]] auto judge(record<state_type> const& game) const
                -> std::optional<reason_code>
        {
                auto const& s = game.state();
                if (auto const end = terminal<V.goals>()(transition(), s); end) { // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                        auto const value = utility<V.goals>()(*end, s, m_side);   // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                        return value > 0 ? reason_code::i_win : value < 0 ? reason_code::i_give_up
                                                                          : reason_code::draw;
                }
                return game.draw(transition()) ? std::optional(reason_code::draw) : std::nullopt;
        }

        // Once a game has come to its end, no later action changes how.
        void make(action_type const& a)
        {
                m_game.make(transition(), a);
                m_actions.push_back(a);
                if (not m_verdict) {
                        m_verdict = judge(m_game);
                }
        }

        void start(state_type const& s, dctl::color side, std::chrono::minutes time, int num_actions)
        {
                m_start = s;
                m_side  = side;
                m_left  = time;
                m_game  = record<state_type>(s, V.draws); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                m_actions.clear();
                m_verdict   = judge(m_game);
                m_max_plies = 2 * num_actions;
                m_search.clear_hash();
        }

        // Goes back to where so many actions were played.
        void go_back(std::size_t num_plies)
        {
                auto const actions = std::vector(m_actions.begin(), m_actions.begin() + static_cast<std::ptrdiff_t>(num_plies));
                m_actions.clear();
                m_game    = record<state_type>(m_start, V.draws); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                m_verdict = judge(m_game);
                for (auto const& a : actions) {
                        make(a);
                }
        }

        // Whether that many actions are all there are to a game.
        [[nodiscard]] auto is_full(std::size_t num_actions) const
                -> bool
        {
                return m_max_plies != 0 and std::cmp_greater_equal(num_actions, m_max_plies);
        }

        // Whether the game is over, but for the one to move to say so.
        [[nodiscard]] auto is_over() const
                -> bool
        {
                return m_verdict or is_full(m_actions.size());
        }

        // Starts the search for an action, which that sends. After that it searches in the time of the other side, whatever it may play.
        void think()
        {
                constexpr auto num_more_actions = 30; // how many more a game is taken to last without a limit

                auto const actions     = transition::actions(m_game.state());
                auto const num_actions = m_max_plies == 0 ? num_more_actions : (m_max_plies - static_cast<int>(m_actions.size()) + 1) / 2;
                auto const l           = limits{
                        .depth = actions.size() == 1 ? 1 : limits::max_depth,
                        .time  = hub::time_per_action(m_left, std::chrono::milliseconds::zero(), num_actions)
                };
                auto const on_end = [this, any = actions[0], start = clock::now()](iteration<action_type> const& found, bool was_stopped) -> std::optional<record<state_type>> {
                        m_elapsed = clock::now() - start;
                        if (was_stopped) {
                                return std::nullopt;
                        }
                        m_answer = found.actions.empty() ? any : found.actions[0];
                        send(to_move(*m_answer, m_elapsed));

                        auto next = m_game;
                        next.make(transition(), *m_answer);
                        return m_can_ponder and not m_verdict and not judge(next) and not is_full(m_actions.size() + 1) ? std::optional(std::move(next)) : std::nullopt;
                };
                m_search.go(transition(), m_game, l, false, [](auto const&) -> void {}, on_end);
        }

        // Has the search end, and makes the action that it has sent, if it got to that.
        void settle()
        {
                m_search.stop();
                m_left -= std::chrono::duration_cast<std::chrono::milliseconds>(std::exchange(m_elapsed, clock::duration::zero()));
                if (auto const a = std::exchange(m_answer, std::nullopt); a) {
                        make(*a);
                }
        }

        void count(reason_code r)
        {
                if (m_on_game) {
                        auto const value = r == reason_code::i_win ? std::optional(+1) : r == reason_code::i_give_up ? std::optional(-1)
                                                                                 : r == reason_code::draw            ? std::optional(0)
                                                                                                                     : std::nullopt;
                        m_on_game({.start = m_start, .actions = m_actions, .side = m_side, .other_name = m_other_name, .value = value});
                }
                switch (r) {
                        case reason_code::i_win:
                                ++m_tally.wins;
                                break;
                        case reason_code::draw:
                                ++m_tally.draws;
                                break;
                        case reason_code::i_give_up:
                                ++m_tally.losses;
                                break;
                        case reason_code::unknown:
                        default:
                                ++m_tally.unfinished;
                                break;
                }
        }

        // Ends the game, and waits for the other side to confirm that. Returns whether there can be another one.
        [[nodiscard]] auto end(reason_code r, bool is_last)
                -> bool
        {
                count(r);
                send(gameend{.reason = r, .stop = is_last ? stop_code::stop : stop_code::next_game});
                while (auto const m = receive()) {
                        if (auto const* const e = std::get_if<gameend>(&*m)) {
                                return not is_last and e->stop == stop_code::next_game;
                        }
                        if (std::holds_alternative<backreq>(*m)) {
                                send(backacc{.acceptance = back_code::declined});
                        } else if (std::holds_alternative<gamereq>(*m)) {
                                m_pending = m;
                                return true;
                        }
                }
                return false;
        }

        // Confirms that the other side ends the game. A result that is certain goes before what the other side makes of it.
        [[nodiscard]] auto confirm(gameend const& e, bool is_last)
                -> bool
        {
                auto const mirrored = [&] -> reason_code {
                        switch (e.reason) {
                                case reason_code::i_win:
                                        return reason_code::i_give_up;
                                case reason_code::i_give_up:
                                        return reason_code::i_win;
                                case reason_code::draw:
                                case reason_code::unknown:
                                default:
                                        return e.reason;
                        }
                };
                count(m_verdict.value_or(mirrored()));
                is_last = is_last or e.stop == stop_code::stop;
                send(gameend{.reason = reason_code::unknown, .stop = is_last ? stop_code::stop : stop_code::next_game});
                return not is_last;
        }

        // Numbers the moves as the protocol does: the first one is 1, also where it is black that starts with it.
        void answer(backreq const& b)
        {
                auto const is_white_first = m_start.to_move() == dctl::color::white;
                auto const ply            = (2 * (b.move_number - 1)) + (b.color_to_move == color::white ? 0 : 1) - (is_white_first ? 0 : 1);
                if (ply < 0 or static_cast<std::size_t>(ply) > m_actions.size()) {
                        send(backacc{.acceptance = back_code::declined});
                        return;
                }
                send(backacc{.acceptance = back_code::accepted});
                go_back(static_cast<std::size_t>(ply));
        }

        // Makes the action of the other side, and returns whether there is such a one.
        [[nodiscard]] auto accept(move const& a)
                -> bool
        {
                auto const found = dctl::detail::find_action(transition::actions(m_game.state()), a.from_field, a.to_field, a.captured_pieces);
                if (found) {
                        make(*found);
                }
                return found.has_value();
        }

        // Obeys a message, and returns whether there can be another game if this one is over.
        [[nodiscard]] auto obey(message const& m, bool is_last)
                -> std::optional<bool>
        {
                if (auto const* const e = std::get_if<gameend>(&m)) {
                        return confirm(*e, is_last);
                }
                if (std::holds_alternative<gamereq>(m)) {
                        count(m_verdict.value_or(reason_code::unknown));
                        m_pending = m;
                        return true;
                }
                if (auto const* const a = std::get_if<move>(&m); a != nullptr and not is_own_turn() and not accept(*a)) {
                        auto const text = std::format("illegal move: {}", write_message(*a));
                        m_log(text);
                        send(chat{.text = text});
                        return end(reason_code::unknown, is_last);
                }
                if (auto const* const b = std::get_if<backreq>(&m)) {
                        answer(*b);
                }
                return std::nullopt;
        }

        // Plays the game to its end, and returns whether there can be another one. It waits for the other side while a search goes on, for
        // an action or in the time of the other side.
        [[nodiscard]] auto play(bool is_last)
                -> bool
        {
                while (true) {
                        if (is_own_turn()) {
                                if (is_over()) {
                                        return end(m_verdict.value_or(reason_code::unknown), is_last);
                                }
                                think();
                        } else if (m_can_ponder and not is_over()) {
                                m_search.ponder(transition(), m_game);
                        }
                        auto const m = receive();
                        settle();
                        if (not m) {
                                count(m_verdict.value_or(reason_code::unknown));
                                return false;
                        }
                        if (auto const is_next = obey(*m, is_last); is_next) {
                                return *is_next;
                        }
                }
        }

        // Answers a request, and returns whether the game is on.
        [[nodiscard]] auto accept(gamereq const& r)
                -> bool
        {
                auto const reply = [&](acceptance_code a) -> bool {
                        send(gameacc{.follower_name = m_name, .acceptance = a});
                        return a == acceptance_code::accepted;
                };
                if (r.version != protocol_version) {
                        return reply(acceptance_code::other_version);
                }
                auto const s = r.start == starting_position::normal
                                       ? std::optional(initial_state<V>())                                                                                   // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                                       : dctl::detail::read_squares<V, dctl::detail::dxp_token_set>(std::to_underlying(r.color_to_move_first) + r.position); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                if (not s) {
                        return reply(acceptance_code::not_this_game);
                }
                m_other_name = r.initiator_name;
                start(*s, r.follower_color == color::white ? dctl::color::white : dctl::color::black, r.thinking_time, r.number_of_moves);
                return reply(m_verdict ? acceptance_code::not_this_game : acceptance_code::accepted);
        }

        // Asks for a game, and returns the answer, or nullopt when there comes none.
        [[nodiscard]] auto ask(gamereq const& r)
                -> std::optional<acceptance_code>
        {
                send(r);
                while (auto const m = receive()) {
                        if (auto const* const a = std::get_if<gameacc>(&*m)) {
                                m_other_name = a->follower_name;
                                m_log(std::format("{} is the follower", a->follower_name));
                                return a->acceptance;
                        }
                }
                return std::nullopt;
        }

public:
        // In the time of the other side it searches the position before it, unless it cannot ponder. The hash table has a size in MiB. The log gets what the other side has to say, and what goes wrong.
        [[nodiscard]] engine(Connection* c, std::string_view name, std::uint64_t mebibytes, std::function<void(std::string_view)> log, bool can_ponder = true)
                : m_connection(c)
                , m_name(name)
                , m_log(std::move(log))
                , m_can_ponder(can_ponder)
                , m_start(initial_state<V>()) // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                , m_game(m_start, V.draws)    // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        {
                m_search.resize_hash(dctl::detail::search::num_sets(mebibytes));
        }

        // Has a function get every game once it is over.
        void on_game(std::function<void(game_type const&)> f)
        {
                m_on_game = std::move(f);
        }

        // Plays every game that the other side asks for, until there are no more.
        [[nodiscard]] auto follow()
                -> tally
        {
                m_tally = {};
                while (auto const m = receive()) {
                        if (auto const* const r = std::get_if<gamereq>(&*m)) {
                                if (accept(*r) and not play(false)) {
                                        break;
                                }
                        } else if (auto const* const e = std::get_if<gameend>(&*m); e != nullptr and e->stop == stop_code::stop) {
                                break;
                        }
                }
                return m_tally;
        }

        // Asks the other side for the games of a match, and plays them.
        [[nodiscard]] auto initiate(match<state_type> const& games)
                -> tally
        {
                m_tally = {};
                for (auto i = 0; i < games.num_games; ++i) {
                        auto const s    = games.openings.empty() ? initial_state<V>() : games.openings[static_cast<std::size_t>(i / 2) % games.openings.size()]; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                        auto const side = i % 2 == 0 ? games.side : not games.side;
                        // The protocol has its normal start with white to move.
                        auto const is_normal = V.setup == setup() and s == initial_state<V>(); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

                        start(s, side, games.time, games.num_actions);
                        auto const position = std::format("{:dxp}", s);
                        auto const reply    = ask({
                                .initiator_name      = m_name,
                                .follower_color      = side == dctl::color::white ? color::black : color::white,
                                .thinking_time       = games.time,
                                .number_of_moves     = games.num_actions,
                                .start               = is_normal ? starting_position::normal : starting_position::given,
                                .color_to_move_first = s.to_move() == dctl::color::white ? color::white : color::black,
                                .position            = is_normal ? "" : position.substr(1),
                        });
                        if (reply == acceptance_code::not_this_game) {
                                continue;
                        }
                        if (reply != acceptance_code::accepted or not play(i + 1 == games.num_games)) {
                                break;
                        }
                }
                return m_tally;
        }
};

} // namespace ludi::dctl::dxp

#endif // LUDI_DCTL_DETAIL_UI_DXP_ENGINE_HPP
