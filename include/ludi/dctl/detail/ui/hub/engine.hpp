//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_HUB_ENGINE_HPP
#define LUDI_DCTL_DETAIL_UI_HUB_ENGINE_HPP

#include <ludi/dctl/detail/search/limits.hpp> // limits
#include <ludi/dctl/detail/search/table.hpp>  // num_sets
#include <ludi/dctl/detail/ui/hub/game.hpp>   // breakthrough, frisian, game, killer, losing, normal
#include <ludi/dctl/detail/ui/hub/limits.hpp> // read_limits, read_number
#include <ludi/dctl/detail/ui/hub/line.hpp>   // line, quoted
#include <ludi/dctl/detail/ui/hub/player.hpp> // player
#include <ludi/dctl/detail/ui/version.hpp>    // version
#include <algorithm>                          // clamp
#include <array>                              // array
#include <concepts>                           // same_as
#include <cstddef>                            // size_t
#include <cstdint>                            // uint64_t
#include <format>                             // format
#include <optional>                           // optional
#include <string>                             // string
#include <string_view>                        // string_view
#include <type_traits>                        // remove_cvref_t
#include <variant>                            // monostate, variant, visit

namespace ludi::dctl::hub {

// Where the lines to and from the other side go: receive waits for the next line, and returns none once there will be no more.
// A search in another thread sends lines too, so send is for more than one thread at a time.
template<class T>
concept channel = requires (T& t, std::string_view text) {
        { t.receive() } -> std::same_as<std::optional<std::string>>;
        t.send(text);
};

// An engine that a graphical interface plays draughts with, over version 2 of the Hub protocol. It does nothing but wait for the
// next line and obey it at once, as every search has a thread of its own.
// https://github.com/rhalbersma/hub/blob/master/protocol.txt
//
// It plays the given games, and the first of them until it is told which.
template<channel Channel, game... Games>
        requires (sizeof...(Games) > 0)
class basic_engine
{
        // The size of the hash table, in MiB.
        static constexpr std::uint64_t min_hash     = 1;
        static constexpr std::uint64_t default_hash = 64;
        static constexpr std::uint64_t max_hash     = sizeof(std::size_t) > 4 ? 65'536 : 1'024;

        template<game G>
        using player_type = player<G::variant>; // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized

        Channel* m_channel;
        std::string m_variant = std::string(std::array{std::string_view(Games::name)...}.front());
        std::uint64_t m_hash  = default_hash;
        std::variant<std::monostate, player_type<Games>...> m_player;
        limits m_limits;
        bool m_is_ready   = false; // whether there is a state to search
        bool m_has_quit   = false;
        bool m_can_ponder = true; // in the time of the other side, without being asked

        void send_error(std::string_view message)
        {
                m_channel->send(std::format("error message={}", quoted(message)));
        }

        [[nodiscard]] static auto names()
                -> std::string
        {
                auto result = std::string();
                (result.append(result.empty() ? "" : " ").append(Games::name), ...);
                return result;
        }

        // Has the player of a game take the place of the one there is, if that game is the chosen one.
        template<game G>
        [[nodiscard]] auto try_player(std::size_t hash_size)
                -> bool
        {
                if (m_variant != G::name) {
                        return false;
                }
                m_player.template emplace<player_type<G>>(hash_size);
                return true;
        }

        void introduce()
        {
                m_channel->send(std::format(R"(id name=Ludi version={} author="Rein Halbersma" country=Netherlands)", detail::version));
                m_channel->send(std::format("param name=variant value={} type=enum values={}", m_variant, hub::quoted(names())));
                m_channel->send(std::format("param name=hash value={} type=int min={} max={}", m_hash, min_hash, max_hash));
                m_channel->send(std::format("param name=ponder value={} type=bool", m_can_ponder));
                m_channel->send("wait");
        }

        void set_parameter(line const& l)
        {
                auto const name  = l.find("name").value_or("");
                auto const value = l.find("value").value_or("");
                if (name == "variant") {
                        m_variant = value;
                } else if (name == "hash") {
                        if (auto const n = read_number<std::uint64_t>(value); n) {
                                m_hash = std::clamp(*n, min_hash, max_hash);
                        } else {
                                send_error(std::format("hash is not {}", value));
                        }
                } else if (name == "ponder") {
                        if (value == "true" or value == "false") {
                                m_can_ponder = value == "true";
                        } else {
                                send_error(std::format("ponder is not {}", value));
                        }
                }
        }

        void initialize()
        {
                auto const hash_size = detail::search::num_sets(m_hash);

                m_is_ready = false;
                m_player   = std::monostate();
                if (not(try_player<Games>(hash_size) or ...)) {
                        send_error(std::format("there is no variant {}", m_variant));
                        return;
                }
                m_channel->send("ready");
        }

        // Calls a function with the player of the chosen variant.
        void with_player(auto fun)
        {
                std::visit(
                        [&](auto& p) -> void {
                                if constexpr (std::same_as<std::remove_cvref_t<decltype(p)>, std::monostate>) {
                                        send_error("init comes first");
                                } else {
                                        fun(p);
                                }
                        },
                        m_player
                );
        }

        void set_state(line const& l)
        {
                with_player([&](auto& p) -> void {
                        auto const error = p.set_state(l.find("pos").value_or(""), l.find("moves").value_or(""));
                        m_is_ready       = not error;
                        if (error) {
                                send_error(*error);
                        }
                });
        }

        void set_limits(line const& l)
        {
                if (auto const found = read_limits(l); found) {
                        m_limits = *found;
                } else {
                        send_error("the level has a number that is not one");
                }
        }

        void go(line const& l)
        {
                with_player([&](auto& p) -> void {
                        if (not m_is_ready) {
                                send_error("there is no position to search");
                                return;
                        }
                        // Without a clock there is no time of the other side, and the limits are to mean what they say.
                        auto const can_ponder = m_can_ponder and not l.contains("analyze") and m_limits.time != limits::max_time;
                        auto const error      = p.go(m_limits, l.contains("think"), l.contains("ponder"), can_ponder, [c = m_channel](std::string_view text) -> void { c->send(text); });
                        if (error) {
                                send_error(*error);
                        }
                });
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
                } else if (command == "pos") {
                        set_state(l);
                } else if (command == "level") {
                        set_limits(l);
                } else if (command == "go") {
                        go(l);
                } else if (command == "ponder-hit") {
                        with_player([](auto& p) -> void { p.ponder_hit(); });
                } else if (command == "stop") {
                        with_player([](auto& p) -> void { p.stop(); });
                } else if (command == "new-game") {
                        with_player([](auto& p) -> void { p.new_game(); });
                } else if (command == "ping") {
                        m_channel->send("pong");
                } else if (command == "quit") {
                        m_has_quit = true;
                }
                // The protocol has both sides ignore what they do not know, so that it can grow.
        }

public:
        [[nodiscard]] explicit basic_engine(Channel* c) noexcept
                : m_channel(c)
        {}

        // Does what it is told, until it is told to quit or the channel closes.
        void run()
        {
                while (not m_has_quit) {
                        auto const text = m_channel->receive();
                        if (not text) {
                                break;
                        }
                        obey(line(*text));
                }
                m_player = std::monostate(); // whose search ends before it does
        }
};

// An engine for the games that the protocol itself has names for.
template<channel Channel>
class engine : public basic_engine<Channel, games::normal, games::killer, games::breakthrough, games::frisian, games::losing>
{
public:
        [[nodiscard]] explicit engine(Channel* c) noexcept
                : engine::basic_engine(c)
        {}
};

} // namespace ludi::dctl::hub

#endif // LUDI_DCTL_DETAIL_UI_HUB_ENGINE_HPP
