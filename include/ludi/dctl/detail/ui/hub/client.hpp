//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_HUB_CLIENT_HPP
#define LUDI_DCTL_DETAIL_UI_HUB_CLIENT_HPP

#include <ludi/dctl/detail/game/record.hpp>          // record
#include <ludi/dctl/detail/state/format.hpp>         // IWYU pragma: keep; formatter
#include <ludi/dctl/detail/state/state.hpp>          // state
#include <ludi/dctl/detail/transition/successor.hpp> // successor
#include <ludi/dctl/detail/ui/hub/action.hpp>        // read_action
#include <ludi/dctl/detail/ui/hub/limits.hpp>        // level
#include <ludi/dctl/detail/ui/hub/line.hpp>          // line, quoted
#include <ludi/dctl/detail/variant.hpp>              // variant
#include <algorithm>                                 // contains, max
#include <chrono>                                    // duration, milliseconds
#include <concepts>                                  // same_as
#include <condition_variable>                        // condition_variable
#include <format>                                    // format
#include <functional>                                // function
#include <mutex>                                     // mutex, unique_lock
#include <optional>                                  // nullopt, optional
#include <ranges>                                    // split
#include <stdexcept>                                 // runtime_error
#include <string>                                    // string
#include <string_view>                               // string_view
#include <thread>                                    // jthread
#include <utility>                                   // move, pair
#include <vector>                                    // vector

namespace ludi::dctl::hub {

// The other side of an engine that speaks Hub: receive waits for its next line, and returns none once there will be no more.
// Another thread may send in the meantime.
template<class T>
concept engine_line = requires (T& t, std::string_view text) {
        { t.receive() } -> std::same_as<std::optional<std::string>>;
        t.send(text);
};

// Gets an engine ready for the games of one variant, with values for its parameters, and returns its name.
template<engine_line Line>
[[nodiscard]] auto prepare(Line& engine, std::string_view variant_name, std::vector<std::pair<std::string, std::string>> const& parameters = {})
        -> std::string
{
        auto name      = std::string("Hub engine");
        auto variants  = std::string("normal"); // of an engine that does not say
        auto const run = [&](std::string_view command, std::string_view last) -> void {
                engine.send(command);
                while (auto const text = engine.receive()) {
                        auto const l = line(*text);
                        if (l.command == last) {
                                return;
                        }
                        if (l.command == "id") {
                                name = l.find("name").value_or(name);
                        } else if (l.command == "param" and l.find("name") == "variant") {
                                variants = l.find("values").value_or("");
                        } else if (l.command == "error") {
                                throw std::runtime_error(std::format("the engine says: {}", l.find("message").value_or("")));
                        }
                }
                throw std::runtime_error("the engine has ended");
        };
        run("hub", "wait");
        if (not std::ranges::contains(std::views::split(variants, ' '), variant_name, [](auto const part) -> std::string_view { return std::string_view(part); })) {
                throw std::runtime_error(std::format("the engine does not play {}, but {}", variant_name, variants));
        }
        if (variants != "normal") {
                engine.send(std::format("set-param name=variant value={}", variant_name));
        }
        for (auto const& [parameter, value] : parameters) {
                engine.send(std::format("set-param name={} value={}", parameter, hub::quoted(value)));
        }
        run("init", "ready");
        return name;
}

// Has an engine that speaks Hub, and is ready, find the actions in the games of one variant. It can take the place of
// dxp::own_search.
template<variant const& V, engine_line Line>
class client
{
        using state_type  = state<V>;     // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using transition  = successor<V>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        using action_type = transition::action_type;

        struct question
        {
                state_type position;
                std::function<void(std::optional<action_type> const&, bool)> answer;
        };

        Line* m_engine;
        std::function<void(std::string_view)> m_fail;

        std::mutex m_mutex;
        std::condition_variable m_has_news;
        std::optional<question> m_question; // that the engine thinks about
        bool m_is_stopped = false;
        bool m_is_gone    = false;
        std::jthread m_listener;

        void close_question()
        {
                m_question.reset();
                m_has_news.notify_one();
        }

        void hear_done(line const& l)
        {
                auto const lock = std::unique_lock<std::mutex>(m_mutex);
                if (not m_question) {
                        return;
                }
                auto const text = l.find("move").value_or("");
                if (m_is_stopped) {
                        m_question->answer(std::nullopt, true);
                } else if (auto const a = read_action(transition::actions(m_question->position), text); a) {
                        m_question->answer(*a, false);
                } else {
                        m_fail(std::format("the engine makes an illegal move: {}", text));
                }
                close_question();
        }

        void hear_end()
        {
                auto const lock = std::unique_lock<std::mutex>(m_mutex);
                m_is_gone       = true;
                if (m_question) {
                        m_fail("the engine has ended");
                        close_question();
                }
        }

        void listen()
        {
                while (auto const text = m_engine->receive()) {
                        if (auto const l = line(*text); l.command == "done") {
                                hear_done(l);
                        }
                }
                hear_end();
        }

public:
        // When the engine plays no more, fail is called in another thread, with what is wrong. Then there comes no action.
        [[nodiscard]] client(Line* engine, std::function<void(std::string_view)> fail)
                : m_engine(engine)
                , m_fail(std::move(fail))
                , m_listener([this] -> void { listen(); })
        {}

        // Waits for the end of what the engine has to say.
        ~client()
        {
                stop();
                m_engine->send("quit");
        }

        client(client const&)                    = delete;
        client(client&&)                         = delete;
        auto operator=(client const&) -> client& = delete;
        auto operator=(client&&) -> client&      = delete;

        void new_game()
        {
                m_engine->send("new-game");
        }

        // The engine gets the whole game, for the sake of repetitions.
        void go(state_type const& start, std::vector<action_type> const& actions, record<state_type> const& game, level const& l, auto on_end)
        {
                auto const lock = std::unique_lock<std::mutex>(m_mutex);
                if (m_is_gone) {
                        m_fail("the engine has ended");
                        return;
                }
                m_is_stopped = false;
                m_question.emplace(game.state(), [on_end = std::move(on_end)](std::optional<action_type> const& a, bool was_stopped) mutable -> void { static_cast<void>(on_end(a, was_stopped)); });

                auto moves = std::string();
                for (auto const& a : actions) {
                        moves += std::format("{}{:hub}", moves.empty() ? "" : " ", a);
                }
                m_engine->send(std::format("pos pos={:hub} moves=\"{}\"", start, moves));
                auto const left = std::chrono::duration<double>(std::max(l.time.value_or(std::chrono::milliseconds::zero()), std::chrono::milliseconds::zero()));
                m_engine->send(std::format("level{} time={:.3f}", l.moves ? std::format(" moves={}", *l.moves) : "", left.count()));
                m_engine->send("go think");
        }

        // An engine has its own way to use the time of the other side, if any, which needs more than this.
        static void ponder(record<state_type> const& /* game */)
        {}

        // Has the engine end its search, and returns when it has.
        void stop()
        {
                auto lock = std::unique_lock<std::mutex>(m_mutex);
                if (m_question) {
                        m_is_stopped = true;
                        m_engine->send("stop");
                        m_has_news.wait(lock, [this] -> bool { return not m_question; });
                }
        }
};

} // namespace ludi::dctl::hub

#endif // LUDI_DCTL_DETAIL_UI_HUB_CLIENT_HPP
