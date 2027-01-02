//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_HUB_BRIDGE_HPP
#define LUDI_DCTL_DETAIL_UI_HUB_BRIDGE_HPP

#include <ludi/dctl/detail/action/format.hpp>        // IWYU pragma: keep; formatter
#include <ludi/dctl/detail/game/record.hpp>          // record
#include <ludi/dctl/detail/state/state.hpp>          // state, initial_state
#include <ludi/dctl/detail/transition/successor.hpp> // successor
#include <ludi/dctl/detail/ui/hub/game.hpp>          // game
#include <ludi/dctl/detail/ui/hub/limits.hpp>        // level, read_level
#include <ludi/dctl/detail/ui/hub/line.hpp>          // line, quoted
#include <ludi/dctl/detail/ui/hub/match.hpp>         // match, read_match
#include <algorithm>                                 // contains
#include <chrono>                                    // milliseconds
#include <concepts>                                  // convertible_to, same_as
#include <deque>                                     // deque
#include <expected>                                  // expected
#include <format>                                    // format
#include <optional>                                  // nullopt, optional
#include <string>                                    // string
#include <string_view>                               // string_view
#include <type_traits>                               // remove_cvref_t, type_identity
#include <utility>                                   // exchange, move
#include <variant>                                   // holds_alternative, monostate, variant, visit
#include <vector>                                    // vector

namespace ludi::dctl::hub {

// An option of an engine, with a value of the type that the protocol has a name for: int, bool or string.
struct parameter
{
        std::string name;
        std::string value;
        std::string type;

        [[nodiscard]] friend auto operator==(parameter const&, parameter const&) -> bool = default;
};

// An engine of another protocol, whatever it is that it plays. What it has to say comes as events of its own.
template<class T>
concept foreign_engine = requires (T& t, std::string_view text) {
        typename T::event;
        { t.name() } -> std::convertible_to<std::string_view>;
        { t.parameters() } -> std::same_as<std::vector<parameter>>;
        { t.set(text, text) } -> std::same_as<bool>;
};

// Why there is no action. An engine that ends the game says what it makes of that, with the words that shogi has for it: resign, draw
// or win.
struct failure
{
        std::string reason;
        std::string claim = {}; // NOLINT(readability-redundant-member-init): GCC and Clang warn about an initializer that leaves it out
};

// The action that an engine has answered with, or why there is none.
template<class Action>
using reply = std::expected<Action, failure>;

// Has an engine of another protocol play for a program that speaks Hub. A game of one variant is up to a session, which knows
// how to ask the engine for an action, and what its events mean.
//
// The lines of Hub and the events of the engine come through one channel, which receive waits for. So nothing here has to look
// whether there is any news, and while the engine thinks, there is still an answer to a ping.
template<class Channel, foreign_engine Engine, template<class, class> class Session, game... Games>
        requires (sizeof...(Games) > 0)
class bridge
{
        template<game G>
        using session_type = Session<G, Engine>;

        template<game G>
        using match_type = match<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        template<game G>
        struct table
        {
                session_type<G> session;
                std::optional<match_type<G>> match; // as the last position has it
        };

        Channel* m_channel;
        Engine* m_engine;
        std::string m_variant;
        std::variant<std::monostate, table<Games>...> m_table;
        level m_level;
        bool m_is_preparing = false; // for its first search, of which the action does not matter
        bool m_is_thinking  = false;
        bool m_is_pondering = false; // on what the engine does not know of
        bool m_has_quit     = false;
        std::deque<std::string> m_postponed;         // until the engine has answered
        std::vector<typename Engine::event> m_early; // before there was a game to hear them

        void send_error(std::string_view message)
        {
                m_channel->send(std::format("error message={}", hub::quoted(message)));
        }

        // The other side waits for an answer, and one without a move is better than none. Hub has no word for the end of a game, so the
        // claim is an argument of our own, which others skip.
        void give_up(failure const& f)
        {
                send_error(f.reason);
                m_channel->send(f.claim.empty() ? "done" : std::format("done claim={}", f.claim));
        }

        // The names of the games that the engine plays.
        [[nodiscard]] auto names() const
                -> std::vector<std::string>
        {
                auto result    = std::vector<std::string>();
                auto const add = [&]<class G>(std::type_identity<G>) -> void {
                        if (m_engine->plays(std::type_identity<G>())) {
                                result.emplace_back(G::name);
                        }
                };
                (add(std::type_identity<Games>()), ...);
                return result;
        }

        void introduce()
        {
                auto values = std::string();
                for (auto const& name : names()) {
                        values += (values.empty() ? "" : " ") + name;
                }
                m_channel->send(std::format("id name={}", hub::quoted(m_engine->name())));
                m_channel->send(std::format("param name=variant value={} type=enum values={}", m_variant, hub::quoted(values)));
                for (auto const& p : m_engine->parameters()) {
                        m_channel->send(std::format("param name={} value={} type={}", p.name, hub::quoted(p.value), p.type));
                }
                m_channel->send("wait");
        }

        void set_parameter(line const& l)
        {
                auto const name  = l.find("name").value_or("");
                auto const value = l.find("value").value_or("");
                if (name == "variant") {
                        m_variant = value;
                } else if (not m_engine->set(name, value)) {
                        send_error(std::format("{} is not set to {}", name, value));
                }
        }

        template<game G>
        [[nodiscard]] auto try_game()
                -> bool
        {
                if (m_variant != G::name) {
                        return false;
                }
                auto& t = m_table.template emplace<table<G>>(session_type<G>(m_engine), std::nullopt);
                for (auto const& e : std::exchange(m_early, {})) {
                        static_cast<void>(t.session.hear(e));
                }
                // Many engines load what they need as they search for the first time, which is not to count in a game.
                m_is_preparing = session_type<G>::has_slow_start;
                if (m_is_preparing) {
                        constexpr auto first_time = std::chrono::milliseconds(100);

                        auto const s  = initial_state<G::variant>();                                                                                                              // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                        m_is_thinking = t.session.go({.start = s, .actions = {}, .record = record<state<G::variant>>(s, G::variant.draws)}, {.average = first_time}).has_value(); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                } else {
                        m_channel->send("ready");
                }
                return true;
        }

        void initialize()
        {
                if (not std::ranges::contains(names(), m_variant) or not(try_game<Games>() or ...)) {
                        send_error(std::format("there is no variant {}", m_variant));
                }
        }

        // Calls a function with the table of the chosen variant, if there is one yet.
        void with_table(auto fun)
        {
                std::visit(
                        [&](auto& t) -> void {
                                if constexpr (std::same_as<std::remove_cvref_t<decltype(t)>, std::monostate>) {
                                        send_error("init comes first");
                                } else {
                                        fun(t);
                                }
                        },
                        m_table
                );
        }

        template<game G>
        void set_match(table<G>& t, line const& l)
        {
                auto found = read_match<G::variant>(l.find("pos").value_or(""), l.find("moves").value_or("")); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
                if (found) {
                        t.match.emplace(*std::move(found));
                } else {
                        t.match.reset();
                        send_error(found.error());
                }
        }

        template<game G>
        void think(table<G>& t, level const& l)
        {
                using transition = successor<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

                if (not t.match) {
                        send_error("there is no position to search");
                } else if (transition::actions(t.match->record.state()).empty()) {
                        send_error("the side to move has no moves");
                } else if (auto const started = t.session.go(*t.match, l); started) {
                        m_is_thinking = true;
                } else {
                        give_up(started.error());
                }
        }

        void go(level const& l)
        {
                with_table([&](auto& t) -> void { think(t, l); });
        }

        // Few of these engines search in the time of the other side when asked, so a search starts when that is over.
        void think_or_ponder(line const& l)
        {
                if (l.contains("ponder")) {
                        m_is_pondering = true;
                } else {
                        go(l.contains("analyze") ? level() : m_level);
                }
        }

        void stop()
        {
                if (std::exchange(m_is_pondering, false)) {
                        go({.move_time = std::chrono::milliseconds(1)});
                } else if (m_is_thinking) {
                        with_table([](auto& t) -> void { t.session.stop(); });
                }
        }

        // What cannot wait for the engine. Returns whether that is so.
        [[nodiscard]] auto obey_at_once(std::string_view command)
                -> bool
        {
                if (command == "ping") {
                        m_channel->send("pong");
                } else if (command == "stop") {
                        stop();
                } else if (command == "quit") {
                        m_has_quit = true;
                } else {
                        return false;
                }
                return true;
        }

        void obey(line const& l)
        {
                auto const command = l.command;
                if (command == "hub") {
                        introduce();
                } else if (command == "set-param") {
                        set_parameter(l);
                } else if (command == "init") {
                        initialize();
                } else if (command == "new-game") {
                        with_table([](auto& t) -> void { t.session.new_game(); });
                } else if (command == "pos") {
                        with_table([&](auto& t) -> void { set_match(t, l); });
                } else if (command == "level") {
                        if (auto const found = read_level(l); found) {
                                m_level = *found;
                        } else {
                                send_error("the level has a number that is not one");
                        }
                } else if (command == "go") {
                        think_or_ponder(l);
                } else if (command == "ponder-hit" and std::exchange(m_is_pondering, false)) {
                        go(m_level);
                }
        }

        void hear(std::string const& text)
        {
                if (not obey_at_once(line(text).command)) {
                        m_postponed.push_back(text);
                }
        }

        void hear(Engine::event const& e)
        {
                if (std::holds_alternative<std::monostate>(m_table)) {
                        m_early.push_back(e);
                        return;
                }
                with_table([&](auto& t) -> void {
                        auto const answer = t.session.hear(e);
                        if (not answer or not m_is_thinking) {
                                return;
                        }
                        m_is_thinking = false;
                        if (std::exchange(m_is_preparing, false)) {
                                m_channel->send("ready");
                        } else if (*answer) {
                                m_channel->send(std::format("done move={:hub}", **answer));
                        } else {
                                give_up(answer->error());
                        }
                });
        }

public:
        [[nodiscard]] bridge(Channel* c, Engine* e)
                : m_channel(c)
                , m_engine(e)
                , m_variant(names().empty() ? "" : names().front())
        {}

        // Goes on until it is told to quit, or the channel closes. After that the engine is not to wait for the rest of a game.
        void run()
        {
                while (not m_has_quit) {
                        auto const news = m_channel->receive();
                        if (not news) {
                                break;
                        }
                        std::visit([&](auto const& x) -> void { hear(x); }, *news);
                        // What had to wait for the engine.
                        while (not m_is_thinking and not m_postponed.empty() and not m_has_quit) {
                                auto const next = std::move(m_postponed.front());
                                m_postponed.pop_front();
                                obey(line(next));
                        }
                }
                if (not std::holds_alternative<std::monostate>(m_table)) {
                        with_table([](auto& t) -> void { t.session.new_game(); });
                }
        }
};

} // namespace ludi::dctl::hub

#endif // LUDI_DCTL_DETAIL_UI_HUB_BRIDGE_HPP
