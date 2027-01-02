//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_CB_HOST_HPP
#define LUDI_DCTL_DETAIL_UI_CB_HOST_HPP

#include <ludi/dctl/detail/state/piece.hpp>          // piece
#include <ludi/dctl/detail/transition/successor.hpp> // successor
#include <ludi/dctl/detail/ui/cb/game.hpp>           // game
#include <ludi/dctl/detail/ui/cb/interface.hpp>      // board, exact_time, increment_unit_shift, king, move, nothing, reply_size, reset_moves, result
#include <ludi/dctl/detail/ui/cb/moves.hpp>          // is_same_result, square_coor, to_move
#include <ludi/dctl/detail/ui/cb/position.hpp>       // position, to_position, write_fen
#include <ludi/dctl/detail/ui/cb/squares.hpp>        // renumber, to_number
#include <ludi/dctl/detail/ui/hub/bridge.hpp>        // parameter, reply
#include <ludi/dctl/detail/ui/hub/limits.hpp>        // level, read_number, to_limits
#include <ludi/dctl/detail/ui/hub/match.hpp>         // match
#include <ludi/dctl/detail/ui/routes.hpp>            // routes
#include <algorithm>                                 // any_of, find_if, max, min
#include <array>                                     // array
#include <atomic>                                    // atomic_ref, memory_order_relaxed
#include <chrono>                                    // duration, milliseconds, seconds
#include <concepts>                                  // same_as
#include <expected>                                  // expected, unexpected
#include <format>                                    // format
#include <optional>                                  // nullopt, optional
#include <span>                                      // span
#include <string>                                    // string
#include <string_view>                               // string_view
#include <type_traits>                               // type_identity
#include <utility>                                   // exchange, move, pair, to_underlying
#include <vector>                                    // vector

// The other side of the API: what CheckerBoard does with an engine.
namespace ludi::dctl::cb {

// The functions of an engine, of which this program calls no two at once.
template<class T>
concept plugin = requires (T& t, board& b, int n, double seconds, std::span<char> text, move& m, std::string_view command) {
        { t.get_move(b, n, seconds, text, n, n, n, m) } -> std::same_as<result>;
        { t.command(command, text) } -> std::same_as<bool>;
};

// The arguments of getmove, and the game that goes before it.
struct request
{
        position from;
        double seconds = 0;
        int info       = 0;
        int more_info  = 0;
        std::string history;

        [[nodiscard]] friend auto operator==(request const&, request const&) -> bool = default;
};

// What getmove has left.
struct response
{
        board squares;
        move made;
        std::string status;
        result value;
};

// What an engine makes of the time. One that does not know of increments finds its share of the clock in the seconds, and one
// that takes their bits for something else can go without them. That share is an average, unless the engine takes far more than
// that, and keeps to the time only when told to use exactly so much.
struct time_habits
{
        bool has_increments = true;
        bool is_exact       = false;
};

// The time to ask of an engine that does not know of the clock. It takes that for an average, and one action can take two and a
// half times as much. So it gets the increment and a share of what is left, except for a buffer that stays on the clock.
[[nodiscard]] constexpr auto average_time(std::chrono::milliseconds left, std::chrono::milliseconds increment) noexcept
        -> std::chrono::microseconds
{
        using std::chrono::microseconds;
        using std::chrono::milliseconds;

        constexpr auto min_buffer = milliseconds(100);
        constexpr auto overhead   = milliseconds(20);
        auto const buffer         = increment + std::max(5 * increment, min_buffer);
        auto const share          = increment + (microseconds(std::max(left - buffer, milliseconds::zero())) / hub::default_num_actions);
        return std::clamp<microseconds>(share, milliseconds(1), std::max<microseconds>(microseconds(left - overhead) / 3, milliseconds(1)));
}

// The time in the way getmove has it.
[[nodiscard]] inline auto with_time(request r, hub::level const& l, time_habits habits = {})
        -> request
{
        constexpr auto units       = std::array{1, 10, 100}; // in milliseconds
        constexpr auto max_number  = 0xFFFF;                 // in half of an int
        constexpr auto half        = 16U;
        constexpr auto max_seconds = 1e6; // which any engine can still count in milliseconds

        auto info            = static_cast<unsigned>(r.info);
        using seconds        = std::chrono::duration<double>;
        auto const increment = l.increment.value_or(std::chrono::milliseconds::zero());
        auto const has_clock = l.time and not l.move_time and not l.moves;
        auto const time      = l.average ? seconds(*l.average) : has_clock ? seconds(average_time(*l.time, increment))
                                                                           : seconds(hub::to_limits(l).time);
        r.seconds            = std::min(time.count(), max_seconds);
        if (l.move_time) {
                info |= exact_time;
        } else if (habits.is_exact) {
                // In less than this, such an engine may not find a move. It then gets an average, of which it can take several times as much.
                constexpr auto min_exact = 1.0;
                constexpr auto overrun   = 5.0;
                if (r.seconds >= min_exact) {
                        info |= exact_time;
                } else {
                        r.seconds /= overrun;
                }
        } else if (habits.has_increments and has_clock) {
                for (auto i = 0UZ; i < units.size(); ++i) {
                        auto const unit = std::chrono::milliseconds(units.at(i));
                        if (std::max(*l.time, increment) <= max_number * unit) {
                                info |= static_cast<unsigned>(i + 1) << increment_unit_shift;
                                r.more_info = static_cast<int>((static_cast<unsigned>(*l.time / unit) << half) | static_cast<unsigned>(increment / unit));
                                break;
                        }
                }
        }
        r.info = static_cast<int>(info);
        return r;
}

// An engine of CheckerBoard in the hands of this program. A search runs wherever the runner has it run, which can be another
// thread, and its response goes into the inbox.
template<plugin Plugin, class Runner, class Inbox>
class host
{
        Plugin* m_plugin;
        Inbox* m_inbox;
        std::optional<std::string> m_game;
        std::string m_name;
        std::optional<int> m_type;
        int m_play_now = 0;
        time_habits m_habits;
        Runner m_runner; // which ends before the rest does

        // The answer to a command, or nullopt where the engine does not know it.
        [[nodiscard]] auto ask(std::string const& command)
                -> std::optional<std::string>
        {
                auto reply = std::array<char, reply_size + 1>();
                if (not m_plugin->command(command, std::span(reply).first(reply_size))) {
                        return std::nullopt;
                }
                return std::string(reply.data());
        }

        [[nodiscard]] auto search(request r)
                -> response
        {
                // Some engines have no such command, and see fewer draws without it.
                static_cast<void>(ask("set gamehist " + r.history));

                auto const once = [&](double seconds, int info, int more_info) -> response {
                        auto status   = std::array<char, reply_size + 1>();
                        auto result   = response{.squares = r.from.squares, .made = {}, .status = {}, .value = {}};
                        result.value  = m_plugin->get_move(result.squares, r.from.to_move, seconds, std::span(status).first(reply_size), m_play_now, info, more_info, result.made);
                        result.status = std::string(status.data());
                        return result;
                };
                auto result = once(r.seconds, r.info, r.more_info);
                if (result.squares == r.from.squares and result.made.oldpiece == nothing) {
                        // It was told to play before it had a move to play, or the time was up before that. So it gets another chance,
                        // for as short as it can, but not exactly that.
                        constexpr auto min_seconds = 0.001;
                        std::atomic_ref(m_play_now).store(0, std::memory_order_relaxed);
                        result = once(min_seconds, 0, 0);
                }
                return result;
        }

public:
        using event = response;

        // An engine can take its game for another one, or for none at all. So the user can name it.
        [[nodiscard]] host(Plugin* p, Inbox* inbox, std::optional<std::string> game = {})
                : m_plugin(p)
                , m_inbox(inbox)
                , m_game(std::move(game))
                , m_name(ask("name").value_or("CheckerBoard engine"))
                , m_type(hub::read_number<int>(ask("get gametype").value_or("")))
        {}

        [[nodiscard]] auto name() const
                -> std::string
        {
                return m_name;
        }

        // An engine from before there was more than one type plays checkers.
        template<game G>
        [[nodiscard]] auto plays(std::type_identity<G> /* game */) const
                -> bool
        {
                return m_game ? *m_game == G::name : m_type.value_or(std::to_underlying(game_type::english)) == std::to_underlying(G::type);
        }

        [[nodiscard]] auto habits() const noexcept
                -> time_habits
        {
                return m_habits;
        }

        // Those of the API that the engine has, and two for what no engine says of itself.
        [[nodiscard]] auto parameters()
                -> std::vector<hub::parameter>
        {
                auto result = std::vector<hub::parameter>();
                for (auto const* const name : {"hashsize", "book", "searchthreads", "enable_wld", "max_dbpieces", "dbmbytes", "enable_mtc", "solve"}) {
                        if (auto value = ask(std::format("get {}", name)); value and hub::read_number<int>(*value)) {
                                result.push_back({.name = name, .value = *std::move(value), .type = "int"});
                        }
                }
                for (auto const* const name : {"dbpath", "mtcpath", "bookfile"}) {
                        if (auto value = ask(std::format("get {}", name)); value) {
                                result.push_back({.name = name, .value = *std::move(value), .type = "string"});
                        }
                }
                result.push_back({.name = "increments", .value = m_habits.has_increments ? "true" : "false", .type = "bool"});
                result.push_back({.name = "exact", .value = m_habits.is_exact ? "true" : "false", .type = "bool"});
                return result;
        }

        [[nodiscard]] auto set(std::string_view name, std::string_view value)
                -> bool
        {
                for (auto const& [habit, own] : {std::pair("increments", &time_habits::has_increments), std::pair("exact", &time_habits::is_exact)}) {
                        if (name == habit) {
                                m_habits.*own = value == "true";
                                return m_habits.*own or value == "false";
                        }
                }
                return ask(std::format("set {} {}", name, value)).has_value();
        }

        // Starts a search. There is no other until this one has its response.
        void start(request r)
        {
                std::atomic_ref(m_play_now).store(0, std::memory_order_relaxed);
                m_runner.run([this, asked = std::move(r)] -> void { m_inbox->push(search(asked)); });
        }

        // Has the search respond as soon as it can.
        void stop()
        {
                std::atomic_ref(m_play_now).store(1, std::memory_order_relaxed);
        }

        ~host()
        {
                stop();
        }

        host(host const&)                    = delete;
        host(host&&)                         = delete;
        auto operator=(host const&) -> host& = delete;
        auto operator=(host&&) -> host&      = delete;
};

// A game of one variant for a bridge from Hub.
template<game G, class Host>
class session
{
        using match_type  = hub::match<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using transition  = successor<G::variant>;  // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using action_type = transition::action_type;

        Host* m_host;
        bool m_is_new = true;
        std::optional<typename match_type::state_type> m_state;

        // The game since the last capture or move by a pawn.
        [[nodiscard]] static auto history(match_type const& m)
                -> std::string
        {
                auto s          = m.start;
                auto moves      = std::string();
                auto start      = s;
                auto const text = [](auto sq) -> int { return renumber(G::type, to_number(G::variant.board, detail::square_coor<G>(sq))); };
                for (auto const& a : m.actions) {
                        s = transition::result(s, a);
                        if (a.is_jump() or a.with() != piece::king) {
                                start = s;
                                moves.clear();
                        } else {
                                moves += std::format(" {}-{}", text(a.from()), text(a.dest()));
                        }
                }
                return write_fen<G>(to_position<G>(start)) + moves;
        }

        // Whether a move that the engine tells of has the same result as an action.
        [[nodiscard]] static auto is_made(match_type::state_type const& s, move const& m, action_type const& a)
                -> bool
        {
                return std::ranges::any_of(dctl::detail::routes(s), [&](auto const& r) -> bool {
                        return r.action == a and is_same_result(to_move<G>(s, r), m);
                });
        }

public:
        // The databases and the book.
        static constexpr auto has_slow_start = true;

        [[nodiscard]] explicit session(Host* h)
                : m_host(h)
        {}

        void new_game()
        {
                m_is_new = true;
        }

        // Returns why there is no answer to come, if so, but there always is one.
        [[nodiscard]] auto go(match_type const& m, hub::level const& l)
                -> std::expected<void, hub::failure>
        {
                m_state = m.record.state();
                m_host->start(with_time({.from = to_position<G>(*m_state), .info = std::exchange(m_is_new, false) ? static_cast<int>(reset_moves) : 0, .history = history(m)}, l, m_host->habits()));
                return {};
        }

        void stop()
        {
                m_host->stop();
        }

        // The engine makes its move on the board. CheckerBoard looks there in checkers only, and some engines for other games leave
        // the board as it is, and only tell the move.
        [[nodiscard]] auto hear(response const& r) const
                -> std::optional<hub::reply<action_type>>
        {
                if (not m_state) {
                        return std::nullopt;
                }
                auto const actions     = transition::actions(*m_state);
                auto const is_on_board = [&](auto const& a) -> bool { return to_position<G>(transition::result(*m_state, a)).squares == r.squares; };
                auto it                = std::ranges::find_if(actions, is_on_board);
                if (it == actions.end() and r.made.oldpiece != nothing) {
                        it = std::ranges::find_if(actions, [&](auto const& a) -> bool { return is_made(*m_state, r.made, a); });
                }
                if (it == actions.end()) {
                        return std::unexpected(hub::failure{.reason = std::format("no legal move leads to what the engine has made of the board: {}", r.status)});
                }
                return *it;
        }
};

} // namespace ludi::dctl::cb

#endif // LUDI_DCTL_DETAIL_UI_CB_HOST_HPP
