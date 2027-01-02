//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_EXAMPLE_DREF_GAME_HPP
#define LUDI_DCTL_EXAMPLE_DREF_GAME_HPP

#include <cstdint>     // uint8_t
#include <memory>      // unique_ptr
#include <optional>    // optional
#include <span>        // span
#include <string>      // string
#include <string_view> // string_view

namespace dref {

enum class verdict : std::uint8_t
{
        none,
        white,
        black,
        draw,
};

struct ending
{
        verdict winner = verdict::none;
        std::string reason;
};

// A game of any variant, for a program that learns only while it runs which one it is. The legal moves of a position have
// the numbers from 0 to num_moves().
class game
{
public:
        virtual ~game();

        [[nodiscard]] virtual auto clone() const -> std::unique_ptr<game> = 0;

        // Starts again from a position, unless it is not legal: then nothing changes.
        [[nodiscard]] virtual auto set_fen(std::string_view fen) -> bool = 0;
        [[nodiscard]] virtual auto fen() const -> std::string            = 0;

        // The side to move and what is on each square, as Hub writes a position.
        [[nodiscard]] virtual auto squares() const -> std::string = 0;

        // What Hub has after "pos": the last position that cannot come back, and the moves since then.
        [[nodiscard]] virtual auto hub_position() const -> std::string = 0;

        [[nodiscard]] virtual auto num_moves() const -> int           = 0;
        [[nodiscard]] virtual auto from(int move) const -> int        = 0;
        [[nodiscard]] virtual auto dest(int move) const -> int        = 0;
        [[nodiscard]] virtual auto hub(int move) const -> std::string = 0;
        [[nodiscard]] virtual auto pdn(int move) const -> std::string = 0;

        // The legal move that a text in either notation stands for.
        [[nodiscard]] virtual auto find(std::string_view text) const -> std::optional<int> = 0;

        virtual void make(int move)               = 0;
        [[nodiscard]] virtual auto undo() -> bool = 0;

        // The lines of this many moves that start with this one. A capture counts once, or once for every order.
        [[nodiscard]] virtual auto perft(int move, int depth, bool every_order) const -> long long = 0;

        [[nodiscard]] virtual auto judge() const -> ending = 0;

protected:
        // Copied and moved as a whole only, by the class that derives from it.
        game()                               = default;
        game(game const&)                    = default;
        game(game&&)                         = default;
        auto operator=(game const&) -> game& = default;
        auto operator=(game&&) -> game&      = default;
};

// Seen with white at the bottom, from the lower left corner
struct location
{
        int column;
        int row;
};

// What there is to know of a variant without playing it.
struct entry
{
        std::string_view name;
        std::string_view hub_name;
        std::string_view alias; // may be empty
        int width;
        int height;
        int num_squares;
        auto (*game_type)() -> std::string; // the tag of PDN
        auto (*locate)(int square) -> location;
        auto (*create)() -> std::unique_ptr<game>;
};

// In three parts, as the compiler takes a while for each variant.
[[nodiscard]] auto large_boards() -> std::span<entry const>;
[[nodiscard]] auto numbered_boards() -> std::span<entry const>;
[[nodiscard]] auto lettered_boards() -> std::span<entry const>;

[[nodiscard]] auto all_variants() -> std::span<entry const>;

// By any of its names, or a null pointer
[[nodiscard]] auto find_variant(std::string_view name) -> entry const*;

} // namespace dref

#endif // LUDI_DCTL_EXAMPLE_DREF_GAME_HPP
