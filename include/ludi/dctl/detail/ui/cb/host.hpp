//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_CB_HOST_HPP
#define LUDI_DCTL_DETAIL_UI_CB_HOST_HPP

#include <ludi/dctl/detail/state/piece.hpp>          // piece
#include <ludi/dctl/detail/transition/successor.hpp> // successor
#include <ludi/dctl/detail/ui/cb/game.hpp>           // game
#include <ludi/dctl/detail/ui/cb/interface.hpp>      // board, exact_time, increment_unit_shift, king, move, reply_size, reset_moves, result
#include <ludi/dctl/detail/ui/cb/moves.hpp>          // square_coor
#include <ludi/dctl/detail/ui/cb/position.hpp>       // position, to_position, write_fen
#include <ludi/dctl/detail/ui/cb/squares.hpp>        // renumber, to_number
#include <ludi/dctl/detail/ui/hub/bridge.hpp>        // parameter, reply
#include <ludi/dctl/detail/ui/hub/limits.hpp>        // level, read_number, to_limits
#include <ludi/dctl/detail/ui/hub/match.hpp>         // match
#include <algorithm>                                 // find_if, max, min
#include <array>                                     // array
#include <atomic>                                    // atomic_ref, memory_order_relaxed
#include <chrono>                                    // duration, milliseconds, seconds
#include <concepts>                                  // same_as
#include <expected>                                  // unexpected
#include <format>                                    // format
#include <optional>                                  // nullopt, optional
#include <span>                                      // span
#include <string>                                    // string
#include <string_view>                               // string_view
#include <type_traits>                               // type_identity
#include <utility>                                   // exchange, move, to_underlying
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
        std::string status;
        result value;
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

// The time in the way getmove has it. An engine that does not know of increments finds its share of the time in the seconds,
// and one that takes their bits for something else can go without them.
[[nodiscard]] inline auto with_time(request r, hub::level const& l, bool has_increments = true)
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
        } else if (has_increments and has_clock) {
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
        int m_play_now        = 0;
        bool m_has_increments = true;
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

                auto result     = response{.squares = r.from.squares, .status = {}, .value = {}};
                auto const once = [&](double seconds) -> void {
                        auto status    = std::array<char, reply_size + 1>();
                        auto m         = move();
                        result.squares = r.from.squares;
                        result.value   = m_plugin->get_move(result.squares, r.from.to_move, seconds, std::span(status).first(reply_size), m_play_now, r.info, r.more_info, m);
                        result.status  = std::string(status.data());
                };
                once(r.seconds);
                if (result.squares == r.from.squares and std::atomic_ref(m_play_now).exchange(0, std::memory_order_relaxed) != 0) {
                        // It was told to play before it had a move to play. So it gets another chance, for as short as it can.
                        constexpr auto min_seconds = 0.001;
                        once(min_seconds);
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

        // Whether the engine gets to see the clock and its increment.
        [[nodiscard]] auto has_increments() const noexcept
                -> bool
        {
                return m_has_increments;
        }

        // Those of the API that the engine has, and one for what no engine says of itself.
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
                result.push_back({.name = "increments", .value = m_has_increments ? "true" : "false", .type = "bool"});
                return result;
        }

        [[nodiscard]] auto set(std::string_view name, std::string_view value)
                -> bool
        {
                if (name == "increments") {
                        m_has_increments = value == "true";
                        return m_has_increments or value == "false";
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

        // Returns whether there is an answer to come, as there always is.
        [[nodiscard]] auto go(match_type const& m, hub::level const& l)
                -> bool
        {
                m_state = m.record.state();
                m_host->start(with_time({.from = to_position<G>(*m_state), .info = std::exchange(m_is_new, false) ? static_cast<int>(reset_moves) : 0, .history = history(m)}, l, m_host->has_increments()));
                return true;
        }

        void stop()
        {
                m_host->stop();
        }

        // The engine makes its move on the board, and says nothing that is more reliable.
        [[nodiscard]] auto hear(response const& r) const
                -> std::optional<hub::reply<action_type>>
        {
                if (not m_state) {
                        return std::nullopt;
                }
                auto const actions = transition::actions(*m_state);
                auto const it      = std::ranges::find_if(actions, [&](auto const& a) -> bool { return to_position<G>(transition::result(*m_state, a)).squares == r.squares; });
                if (it == actions.end()) {
                        return std::unexpected(std::format("no legal move leads to what the engine has made of the board: {}", r.status));
                }
                return *it;
        }
};

} // namespace ludi::dctl::cb

#endif // LUDI_DCTL_DETAIL_UI_CB_HOST_HPP
