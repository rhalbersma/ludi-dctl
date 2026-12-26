//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/ui/cb.hpp> // board, engine, games, move, reply_size
#include <cstdlib>             // atexit
#include <memory>              // default_delete, make_unique
#include <span>                // span
#include <utility>             // to_underlying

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

// CheckerBoard loads and unloads its engines as the user selects them. What atexit has registered runs as this library
// leaves, and gives the memory of the hash table back.
[[nodiscard]] auto the_engine()
        -> engine_type&
{
        static auto* const e = [] -> engine_type* {
                static engine_type* p = std::make_unique<engine_type>().release();
                static_cast<void>(std::atexit([] -> void { std::default_delete<engine_type>()(p); }));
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
        return std::to_underlying(the_engine().get_move(*squares, color, max_time, std::span(status, cb::reply_size), *play_now, info, more_info, *move));
}

auto LUDI_DCTL_CB_CALL enginecommand(char const* command, char* reply) noexcept
        -> int
{
        return the_engine().command(command, std::span(reply, cb::reply_size)) ? 1 : 0;
}

auto LUDI_DCTL_CB_CALL islegal(cb::board* squares, int color, int from, int to, cb::move* move) noexcept
        -> int
{
        return engine_type::is_legal(*squares, color, from, to, *move) ? 1 : 0;
}

} // extern "C"
// NOLINTEND(bugprone-exception-escape)
