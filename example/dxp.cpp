//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "dxp_match.hpp"        // number, options, play, set, usage
#include <ludi/dctl/ui/dxp.hpp> // end_mark, engine, read_text
#include <ludi/dctl/ui/hub.hpp> // games
#include <cstddef>              // size_t
#include <cstdint>              // uint64_t
#include <cstdio>               // fflush, stderr, stdout
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <format>               // format
#include <iostream>             // cin
#include <optional>             // optional
#include <print>                // print, println
#include <span>                 // span
#include <stdexcept>            // invalid_argument
#include <string>               // string
#include <string_view>          // string_view
#include <type_traits>          // type_identity

namespace {

namespace dxp = ludi::dctl::dxp;
namespace hub = ludi::dctl::hub;

// The standard input and output, which have the messages and nothing else.
class console
{
        char m_end_mark;

public:
        [[nodiscard]] explicit console(char c)
                : m_end_mark(c)
        {}

        [[nodiscard]] auto receive() const
                -> std::optional<std::string>
        {
                return dxp::read_text(std::cin, m_end_mark);
        }

        void send(std::string_view text) const
        {
                std::print("{}{}", text, m_end_mark);
                std::fflush(stdout);
        }
};

// So there is another place for what is not a message.
void report(std::string_view text)
{
        std::println(stderr, "{}", text);
}

constexpr std::uint64_t default_hash = 64; // MiB

struct options
{
        dxp_match::options match;
        char end_mark      = dxp::end_mark;
        std::uint64_t hash = default_hash;
        bool can_ponder    = true;
};

void set(options& o, std::string_view name, std::string_view value)
{
        if (name == "end" and (value == "null" or value == "newline")) {
                o.end_mark = value == "null" ? dxp::end_mark : '\n';
        } else if (name == "hash") {
                o.hash = dxp_match::number<std::uint64_t>(value);
        } else if (name == "ponder" and (value == "true" or value == "false")) {
                o.can_ponder = value == "true";
        } else if (not dxp_match::set(o.match, name, value)) {
                throw std::invalid_argument(std::format("there is no option {}={}", name, value));
        }
}

[[nodiscard]] auto read_options(std::span<char const* const> args)
        -> options
{
        if (args.size() < 2 or (std::string_view(args[1]) != "follow" and std::string_view(args[1]) != "initiate")) {
                throw std::invalid_argument(std::format("usage: dxp follow|initiate [hash=64] [ponder=true] [end=null] {}", dxp_match::usage));
        }
        auto o = options{.match = {.is_initiator = std::string_view(args[1]) == "initiate"}};
        for (auto const* const arg : args.subspan(2)) {
                auto const text  = std::string_view(arg);
                auto const equal = text.find('=');
                set(o, text.substr(0, equal), equal != std::string_view::npos ? text.substr(equal + 1) : "");
        }
        return o;
}

template<class Game>
void play(options const& o)
{
        auto const name = std::string("Ludi");
        auto c          = console(o.end_mark);
        auto e          = dxp::engine<Game::variant, console>(&c, name, o.hash, report, o.can_ponder); // NOLINT(readability-redundant-parentheses): clang-tidy 23 reads a class-type template parameter as parenthesized
        dxp_match::play<Game>(o.match, name, e);
}

} // namespace

// Plays draughts with another program over the DamExchange protocol: it follows one that asks for games, or asks for them. It reads
// and writes messages as they are, each with a null character at its end, or with end=newline a line for each, to type by hand. What
// brings them to the other side is another program, such as dxp_line, or for a follower on the network
// socat TCP-LISTEN:27531 EXEC:"dxp follow".
// NOLINTNEXTLINE(bugprone-exception-escape): an error in reporting an error may end the program
auto main(int argc, char* argv[]) -> int
{
        namespace games = ludi::dctl::hub::games;

        try {
                auto const o = read_options(std::span(argv, static_cast<std::size_t>(argc)));

                auto const run = [&]<class... Games>(std::type_identity<Games>...) -> bool {
                        auto const try_game = [&]<class Game>(std::type_identity<Game>) -> bool {
                                if (o.match.variant != Game::name) {
                                        return false;
                                }
                                play<Game>(o);
                                return true;
                        };
                        return (try_game(std::type_identity<Games>()) or ...);
                };
                if (not run(std::type_identity<games::normal>(), std::type_identity<games::killer>(), std::type_identity<games::breakthrough>(), std::type_identity<games::frisian>(), std::type_identity<games::losing>())) {
                        throw std::invalid_argument(std::format("there is no variant {}", o.match.variant));
                }
                return EXIT_SUCCESS;
        } catch (std::exception const& e) {
                std::println(stderr, "{}", e.what());
                return EXIT_FAILURE;
        }
}
