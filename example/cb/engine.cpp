//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/cb.hpp> // board, engine, games, move, reply_size
#include "worker.hpp"
#include <chrono>     // minutes, steady_clock
#include <cstdlib>    // atexit
#include <memory>     // default_delete, make_unique
#include <span>       // span
#include <stop_token> // stop_token
#include <utility>    // to_underlying

// An engine for CheckerBoard, which loads a library like this one and calls the three functions below by their names.
// CMakeLists.txt makes one for each game, whose name it gives in LUDI_DCTL_CB_GAME.

#ifdef _WIN32
#define LUDI_DCTL_CB_CALL __stdcall
#else
#define LUDI_DCTL_CB_CALL
#endif

namespace {

namespace cb = ludi::dctl::cb;

using engine_type = cb::engine<cb::games::LUDI_DCTL_CB_GAME>;

// CheckerBoard does not say when a game ends, so there has to be an end to pondering.
constexpr auto max_ponder_time = std::chrono::minutes(1);

struct plugin
{
        engine_type engine;
        worker ponderer; // which leaves before the engine

        void ponder()
        {
                ponderer.start([this](std::stop_token const& ending) -> void {
                        using clock     = std::chrono::steady_clock;
                        auto const last = clock::now() + max_ponder_time;
                        engine.ponder([&] -> bool { return ending.stop_requested() or clock::now() >= last; });
                });
        }
};

// CheckerBoard loads and unloads its engines as the user selects them. What atexit has registered runs as this library
// leaves, and gives the memory of the hash table back.
[[nodiscard]] auto the_plugin()
        -> plugin&
{
        static auto* const e = [] -> plugin* {
                static plugin* p = std::make_unique<plugin>().release();
                static_cast<void>(std::atexit([] -> void { std::default_delete<plugin>()(p); }));
                return p;
        }();
        return *e;
}

} // namespace

// Nothing that these throw can go through CheckerBoard, so it ends the program.
// NOLINTBEGIN(bugprone-exception-escape)
extern "C" {

auto LUDI_DCTL_CB_CALL getmove(cb::board* squares, int color, double max_time, char* status, int* play_now, int info, int more_info, cb::move* move) noexcept -> int;
auto LUDI_DCTL_CB_CALL enginecommand(char const* command, char* reply) noexcept -> int;
auto LUDI_DCTL_CB_CALL islegal(cb::board* squares, int color, int from, int to, cb::move* move) noexcept -> int;

auto LUDI_DCTL_CB_CALL getmove(cb::board* squares, int color, double max_time, char* status, int* play_now, int info, int more_info, cb::move* move) noexcept
        -> int
{
        auto& p = the_plugin();
        p.ponderer.stop();
        auto const result = p.engine.get_move(*squares, color, max_time, std::span(status, cb::reply_size), *play_now, info, more_info, *move);
        p.ponder();
        return std::to_underlying(result);
}

auto LUDI_DCTL_CB_CALL enginecommand(char const* command, char* reply) noexcept
        -> int
{
        return the_plugin().engine.command(command, std::span(reply, cb::reply_size)) ? 1 : 0;
}

auto LUDI_DCTL_CB_CALL islegal(cb::board* squares, int color, int from, int to, cb::move* move) noexcept
        -> int
{
        return engine_type::is_legal(*squares, color, from, to, *move) ? 1 : 0;
}

} // extern "C"
// NOLINTEND(bugprone-exception-escape)
