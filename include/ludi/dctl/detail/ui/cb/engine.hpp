//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_CB_ENGINE_HPP
#define LUDI_DCTL_DETAIL_UI_CB_ENGINE_HPP

#include <ludi/dctl/detail/game/record.hpp>                // record
#include <ludi/dctl/detail/game/terminal.hpp>              // terminal
#include <ludi/dctl/detail/game/utility.hpp>               // utility
#include <ludi/dctl/detail/search/limits.hpp>              // limits, stopper
#include <ludi/dctl/detail/search/score.hpp>               // in_men
#include <ludi/dctl/detail/search/search.hpp>              // search
#include <ludi/dctl/detail/search/table.hpp>               // num_sets
#include <ludi/dctl/detail/state/basic_state.hpp>          // basic_state
#include <ludi/dctl/detail/transition/basic_successor.hpp> // basic_successor
#include <ludi/dctl/detail/ui/cb/game.hpp>                 // game
#include <ludi/dctl/detail/ui/cb/interface.hpp>            // board, exact_time, increment_unit_mask, increment_unit_shift, move, reset_moves, result
#include <ludi/dctl/detail/ui/cb/moves.hpp>                // list_moves, square_coor, to_move
#include <ludi/dctl/detail/ui/cb/position.hpp>             // position, read_fen, to_position, to_state
#include <ludi/dctl/detail/ui/routes.hpp>                  // routes
#include <ludi/dctl/detail/ui/cb/squares.hpp>              // renumber, to_number
#include <ludi/dctl/detail/ui/hub/limits.hpp>              // default_num_actions, limits, max_time, read_number, time_per_action
#include <ludi/dctl/detail/ui/version.hpp>                 // version
#include <ludi/tree/search/score.hpp>                      // is_loss, is_mate, is_win
#include <algorithm>                                       // clamp, copy_n, find_if, min
#include <atomic>                                          // atomic_ref, memory_order_relaxed
#include <array>                                           // array
#include <chrono>                                          // duration, milliseconds
#include <cstddef>                                         // size_t
#include <cstdint>                                         // uint64_t
#include <format>                                          // format
#include <new>                                             // bad_alloc
#include <mutex>                                           // mutex, unique_lock
#include <optional>                                        // nullopt, optional
#include <ranges>                                          // split
#include <span>                                            // span
#include <stop_token>                                      // stop_token
#include <string>                                          // string
#include <string_view>                                     // string_view
#include <utility>                                         // exchange, move

namespace ludi::dctl::cb {

// Copies a text into a buffer of another program, cut off where that is too small, with a null character after it.
inline void write(std::span<char> buffer, std::string_view text)
{
        if (buffer.empty()) {
                return;
        }
        auto const size = std::min(text.size(), buffer.size() - 1);
        std::ranges::copy_n(text.begin(), static_cast<std::ptrdiff_t>(size), buffer.begin());
        buffer[size] = '\0';
}

// The time for the next action, from the arguments of getmove. An increment comes with all that is left on the clock.
[[nodiscard]] inline auto time_for_move(double seconds, int info, int more_info)
        -> std::chrono::milliseconds
{
        constexpr auto half     = 16U; // the bits of the increment, below those of the time left
        constexpr auto low_half = 0xFFFFU;
        constexpr auto units    = std::array{0, 1, 10, 100}; // in milliseconds

        auto const unit = std::chrono::milliseconds(units.at((static_cast<unsigned>(info) >> increment_unit_shift) & increment_unit_mask));
        if (unit != std::chrono::milliseconds::zero()) {
                auto const packed = static_cast<unsigned>(more_info);
                return hub::time_per_action((packed >> half) * unit, (packed & low_half) * unit, hub::default_num_actions);
        }
        constexpr auto max_seconds = static_cast<double>(limits::max_time.count());
        auto const time            = seconds > 0 ? std::min(seconds, max_seconds) : 0.0; // which is what no number becomes, too
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::duration<double>(time));
}

// An engine for CheckerBoard, which has it in a library of its own for each game. It calls command and is_legal from its
// window while get_move is at work in another thread.
template<game G>
class engine
{
        using state_type = basic_state<G::variant>;     // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using transition = basic_successor<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        // The size of the hash table, in MiB.
        static constexpr std::uint64_t min_hash     = 1;
        static constexpr std::uint64_t default_hash = 64;
        static constexpr std::uint64_t max_hash     = sizeof(std::size_t) > 4 ? 65'536 : 1'024;

        // What a command leaves for the next search.
        struct settings
        {
                std::uint64_t hash = default_hash;
                bool can_ponder    = true;
                std::optional<record<state_type>> game;
        };

        std::mutex m_mutex; // of the settings
        settings m_settings;
        std::mutex m_search_mutex;                     // of what follows
        search<state_type, G::variant.goals> m_search; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        std::uint64_t m_hash = 0;                      // the size that the search has, or none yet
        std::optional<record<state_type>> m_next;      // the game after its own action, to ponder

        [[nodiscard]] static auto number(auto sq)
                -> int
        {
                return renumber(G::type, to_number(G::variant.board, detail::square_coor<G>(sq)));
        }

        // The game up to a list of moves with spaces between them, which all are by kings, and capture nothing.
        [[nodiscard]] static auto read_game(std::string_view text)
                -> std::optional<record<state_type>>
        {
                auto const space = std::min(text.find(' '), text.size());
                auto const p     = read_fen<G>(text.substr(0, space));
                auto const s     = p ? to_state<G>(*p) : std::nullopt;
                if (not s) {
                        return std::nullopt;
                }
                auto game = record<state_type>(*s, G::variant.draws);
                for (auto const part : std::views::split(text.substr(space), ' ')) {
                        auto const word = std::string_view(part);
                        if (word.empty()) {
                                continue;
                        }
                        auto const dash    = std::min(word.find('-'), word.size());
                        auto const from    = hub::read_number<int>(word.substr(0, dash));
                        auto const dest    = hub::read_number<int>(word.substr(std::min(dash + 1, word.size())));
                        auto const actions = transition::actions(game.state());
                        auto const a       = std::ranges::find_if(actions, [&](auto const& x) -> bool {
                                return not x.is_jump() and number(x.from()) == from and number(x.dest()) == dest;
                        });
                        if (a == actions.end()) {
                                return std::nullopt;
                        }
                        game.make(transition(), *a);
                }
                return game;
        }

        // Gives the search a hash table, which is smaller than asked for where there is no memory for that.
        void allocate(std::uint64_t mebibytes)
        {
                m_hash = mebibytes;
                for (auto size = mebibytes;; size /= 2) {
                        try {
                                m_search.resize_hash(dctl::detail::search::num_sets(size));
                                return;
                        } catch (std::bad_alloc const&) {
                                if (size <= min_hash) {
                                        throw;
                                }
                        }
                }
        }

        [[nodiscard]] auto can_ponder()
                -> bool
        {
                auto const lock = std::unique_lock(m_mutex);
                return m_settings.can_ponder;
        }

        // Has the search take over the settings, and returns the game that leads to a state, as far as it is known.
        [[nodiscard]] auto prepare(state_type const& s, bool is_new_game)
                -> record<state_type>
        {
                auto next = [&] -> settings {
                        auto const lock = std::unique_lock(m_mutex);
                        return {.hash = m_settings.hash, .game = std::exchange(m_settings.game, std::nullopt)};
                }();
                if (m_hash != next.hash) {
                        allocate(next.hash);
                } else if (is_new_game) {
                        m_search.clear_hash();
                }
                return next.game and next.game->state() == s ? std::move(*next.game) : record<state_type>(s, G::variant.draws);
        }

        [[nodiscard]] static auto status(auto const& i)
                -> std::string
        {
                auto line = std::string();
                for (auto const& a : i.actions) {
                        line += std::format(" {}{}{}", number(a.from()), a.is_jump() ? 'x' : '-', number(a.dest()));
                }
                auto const seconds = std::chrono::duration<double>(i.total_time).count();
                return std::format("depth {}  score {:.2f}  time {:.1f}s  nodes {} {}", i.depth, dctl::detail::search::in_men<state_type>(i.value), seconds, i.total_nodes, line);
        }

        // A result that is certain, for the side that moves: what the search has proven, or what the game has come to.
        [[nodiscard]] static auto outcome(int value, record<state_type> const& game)
                -> result
        {
                if (ludi::tree::is_win(value)) {
                        return result::win;
                }
                if (ludi::tree::is_loss(value)) {
                        return result::loss;
                }
                return game.draw(transition()) ? result::draw : result::unknown;
        }

        // The answer to a command, or nullopt where there is none.
        [[nodiscard]] auto answer(std::string_view text)
                -> std::optional<std::string>
        {
                auto const take = [&] -> std::string_view {
                        auto const space = std::min(text.find(' '), text.size());
                        auto const word  = text.substr(0, space);
                        text.remove_prefix(std::min(text.find_first_not_of(' ', space), text.size()));
                        return word;
                };
                auto const command = take();
                if (command == "name") {
                        return std::format("Ludi {} {}", G::name, dctl::detail::version);
                }
                if (command == "about") {
                        return std::format("Ludi {} {}\nby Rein Halbersma\nhttps://github.com/rhalbersma/ludi-dctl", G::name, dctl::detail::version);
                }
                if (command == "get") {
                        auto const name = take(); // first, as it shortens the text
                        return get(name, text);
                }
                if (command == "set") {
                        auto const name = take(); // first, as it shortens the text
                        return set(name, text);
                }
                return std::nullopt;
        }

        [[nodiscard]] auto get(std::string_view name, std::string_view value)
                -> std::optional<std::string>
        {
                if (name == "protocolversion") {
                        return "2";
                }
                if (name == "gametype") {
                        return std::format("{}", static_cast<int>(G::type));
                }
                if (name == "movelist") {
                        return list_moves<G>(value);
                }
                if (name == "hashsize") {
                        auto const lock = std::unique_lock(m_mutex);
                        return std::format("{}", m_settings.hash);
                }
                if (name == "ponder") {
                        auto const lock = std::unique_lock(m_mutex);
                        return m_settings.can_ponder ? "1" : "0";
                }
                return std::nullopt;
        }

        [[nodiscard]] auto set(std::string_view name, std::string_view value)
                -> std::optional<std::string>
        {
                if (name == "hashsize") {
                        auto const n = hub::read_number<std::uint64_t>(value);
                        if (not n) {
                                return std::nullopt;
                        }
                        auto const lock = std::unique_lock(m_mutex);
                        m_settings.hash = std::clamp(*n, min_hash, max_hash);
                        return std::format("hashsize set to {}", m_settings.hash);
                }
                if (name == "ponder" and (value == "0" or value == "1")) {
                        auto const lock       = std::unique_lock(m_mutex);
                        m_settings.can_ponder = value == "1";
                        return std::format("ponder set to {}", value);
                }
                if (name == "gamehist") {
                        auto game       = read_game(value);
                        auto const lock = std::unique_lock(m_mutex);
                        m_settings.game = std::move(game);
                        return m_settings.game ? std::optional<std::string>("gamehist set") : std::nullopt;
                }
                return std::nullopt;
        }

public:
        // Searches for an action, makes it on the board, and describes it. A position that no game has is left as it is, and so
        // is one without an action. It looks at play_now, which another thread sets, to see whether to stop at once.
        [[nodiscard]] auto get_move(board& squares, int to_move, double seconds, std::span<char> status_line, int& play_now, int info, int more_info, move& m)
                -> result
        {
                auto const lock     = std::unique_lock(m_search_mutex);
                auto is_out_of_time = stopper(std::stop_token(), {.time = time_for_move(seconds, info, more_info)});
                m                   = {};
                m_next.reset();

                auto const s = to_state<G>({.squares = squares, .to_move = to_move});
                if (not s) {
                        write(status_line, "this is not a position of the game");
                        return result::unknown;
                }
                auto game          = prepare(*s, (static_cast<unsigned>(info) & reset_moves) != 0);
                auto const actions = transition::actions(*s);
                auto const end     = terminal<G::variant.goals>()(transition(), *s);
                auto const lost    = end ? utility<G::variant.goals>()(*end, *s, s->to_move()) : 0;
                if (actions.empty()) {
                        write(status_line, "the game is over");
                        return lost < 0 ? result::loss : result::win;
                }

                // A game does not wait for the score of the only action there is, unless the time is to be used up.
                auto const is_forced = actions.size() == 1 and (static_cast<unsigned>(info) & exact_time) == 0;
                auto const depth     = is_forced ? 1 : limits::max_depth;
                auto const stop      = [&](std::size_t nodes) -> bool {
                        return std::atomic_ref(play_now).load(std::memory_order_relaxed) != 0 or is_out_of_time(nodes);
                };
                auto const found = m_search.deepen(transition(), game, {.first = 1, .last = depth}, stop, [&](auto const& i) -> bool {
                        write(status_line, status(i));
                        return not ludi::tree::is_mate(i.value);
                });
                // Where the goals have ended the game, there is no line, and any action will do.
                auto const best = found.actions.empty() ? actions[0] : found.actions[0];

                for (auto const& r : dctl::detail::routes(*s)) {
                        if (r.action == best) {
                                m = cb::to_move<G>(*s, r);
                                break;
                        }
                }
                game.make(transition(), best);
                squares      = to_position<G>(game.state()).squares;
                auto const r = end ? (lost < 0 ? result::loss : result::win) : outcome(found.value, game);
                if (r == result::unknown) {
                        m_next = std::move(game);
                }
                return r;
        }

        // Searches what get_move has left, in the time of the other side and whatever it may play, until it is told to stop or the time
        // is up. CheckerBoard knows nothing of this, so another thread than the one of get_move has to call it. What it finds stays in
        // the hash table, for the search that follows. There is nothing to do once the result is certain, or when a command has said
        // not to, and then it returns false.
        [[nodiscard]] auto ponder(std::stop_token const& ending, std::chrono::milliseconds time)
                -> bool
        {
                auto const lock = std::unique_lock(m_search_mutex);
                // One that is told to stop before it could start leaves the game to the next.
                if (not m_next or not can_ponder() or ending.stop_requested()) {
                        return false;
                }
                auto const game = std::exchange(m_next, std::nullopt).value(); // NOLINT(bugprone-unchecked-optional-access): it was asked before
                static_cast<void>(m_search.go(transition(), game, {.time = time}, ending, [](auto const&) -> void {}));
                return true;
        }

        // Obeys a command, and says whether it knew it.
        [[nodiscard]] auto command(std::string_view text, std::span<char> reply)
                -> bool
        {
                auto const found = answer(text);
                write(reply, found ? std::string_view(*found) : "?");
                return found.has_value();
        }

        // Whether an action goes from one square to another, by their numbers, and if so, a description of the first that does.
        [[nodiscard]] static auto is_legal(board const& squares, int to_move, int from, int dest, move& m)
                -> bool
        {
                auto const s = to_state<G>({.squares = squares, .to_move = to_move});
                if (not s) {
                        return false;
                }
                auto const all = dctl::detail::routes(*s);
                auto const r   = std::ranges::find_if(all, [&](auto const& x) -> bool { return number(x.action.from()) == from and number(x.action.dest()) == dest; });
                if (r == all.end()) {
                        return false;
                }
                m = cb::to_move<G>(*s, *r);
                return true;
        }
};

} // namespace ludi::dctl::cb

#endif // LUDI_DCTL_DETAIL_UI_CB_ENGINE_HPP
