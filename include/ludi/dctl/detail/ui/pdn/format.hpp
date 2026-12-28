#ifndef LUDI_DCTL_DETAIL_UI_PDN_FORMAT_HPP
#define LUDI_DCTL_DETAIL_UI_PDN_FORMAT_HPP

//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <ludi/dctl/detail/ui/pdn/game.hpp>       // change, comment, game, glyph, item, ply, variation
#include <ludi/dctl/detail/util/format_style.hpp> // parse_style
#include <algorithm>                              // copy
#include <array>                                  // array
#include <cstddef>                                // size_t
#include <cstdint>                                // uint8_t
#include <format>                                 // format, format_error, formatter
#include <string>                                 // string
#include <string_view>                            // string_view
#include <utility>                                // move
#include <variant>                                // get_if
#include <vector>                                 // vector

namespace ludi::dctl::pdn::detail {

// Writes the items of a game on lines of the usual length, with every word in one piece.
class items_writer
{
        static constexpr auto max_width = 80UZ;

        std::string m_text;
        std::size_t m_width = 0;
        bool m_is_open      = true; // where no space is due

public:
        // A text between two marks, of which the last may not be in it.
        static void check(std::string_view text, char last)
        {
                if (text.contains(last)) {
                        throw std::format_error(std::format("a comment or a position cannot have a {} in it", last));
                }
        }

        void word(std::string_view text)
        {
                if (not m_is_open) {
                        auto const is_full = max_width <= m_width + text.size();
                        m_text += is_full ? '\n' : ' ';
                        m_width = is_full ? 0 : m_width + 1;
                }
                m_text += text;
                m_width += text.size();
                m_is_open = false;
        }

        // A comment keeps its own line ends.
        void text(std::string_view text)
        {
                word(text);
                if (auto const n = text.rfind('\n'); n != std::string_view::npos) {
                        m_width = text.size() - n - 1;
                }
        }

        void items(std::vector<item> const& all) // NOLINT(misc-no-recursion): variations are nested
        {
                for (auto const& i : all) {
                        if (auto const* const s = std::get_if<ply>(&i.value)) {
                                if (s->turn) {
                                        word(std::format("{}{}", s->turn->number, s->turn->is_second ? "..." : "."));
                                }
                                word(s->action + s->strength);
                        } else if (auto const* const c = std::get_if<comment>(&i.value)) {
                                check(c->text, '}');
                                text(std::format("{{{}}}", c->text));
                        } else if (auto const* const g = std::get_if<glyph>(&i.value)) {
                                word(std::format("${}", g->number));
                        } else if (auto const* const p = std::get_if<change>(&i.value)) {
                                check(p->text, '/');
                                text(std::format("/{}/", p->text));
                        } else if (auto const* const v = std::get_if<variation>(&i.value)) {
                                word("(");
                                m_is_open = true;
                                items(v->items);
                                m_text += ')';
                                ++m_width;
                        }
                }
        }

        [[nodiscard]] auto str() && -> std::string
        {
                return std::move(m_text);
        }
};

[[nodiscard]] inline auto write_tag(std::string_view name, std::string_view value)
        -> std::string
{
        if (value.ends_with('\\')) {
                throw std::format_error("the value of a tag cannot end with a backslash, which would escape the quote after it");
        }
        auto text = std::format("[{} \"", name);
        for (auto const ch : value) {
                text += ch == '"' ? std::string("\\\"") : std::string(1, ch);
        }
        return text + "\"]\n";
}

// The result as chess has it, and an asterisk for a game without one, one that both sides lost, and the odd ones of a ResultFormat.
[[nodiscard]] constexpr auto chess_result(std::string_view result) noexcept
        -> std::string_view
{
        if (result == "1-0" or result == "2-0") {
                return "1-0";
        }
        if (result == "0-1" or result == "0-2") {
                return "0-1";
        }
        if (result == "1/2-1/2" or result == "1-1") {
                return "1/2-1/2";
        }
        return "*";
}

// The asterisk at the end is there whatever the result, which the standard has in a tag alone.
[[nodiscard]] inline auto to_pdn(game const& g)
        -> std::string
{
        auto text = std::string();
        for (auto const& t : g.tags) {
                text += write_tag(t.name, t.value);
        }
        auto writer = items_writer();
        writer.items(g.items);
        writer.word("*");
        return text + std::move(writer).str() + "\n\n";
}

// A game without a result in its tag has the one at its end. One without two names counts as unfinished, which BayesElo
// skips, where it would take all the nameless for a single player.
[[nodiscard]] inline auto to_bayeselo(game const& g)
        -> std::string
{
        constexpr auto unknown = std::string_view("?");

        auto const white    = g.find("White").value_or(unknown);
        auto const black    = g.find("Black").value_or(unknown);
        auto const tagged   = g.find("Result").value_or("*");
        auto const is_known = [=](auto name) -> bool { return not name.empty() and name != unknown; };
        auto const result   = is_known(white) and is_known(black) ? chess_result(tagged != "*" ? tagged : g.result) : "*";
        return write_tag("White", white) + write_tag("Black", black) + write_tag("Result", result) + std::format("\n{}\n\n", result);
}

enum class game_style : std::uint8_t
{
        pdn,
        bayeselo,
};

inline constexpr auto game_styles = std::array<std::string_view, 2>{"pdn", "bayeselo"};

} // namespace ludi::dctl::pdn::detail

// A game renders as pdn, which is also what it does without a name, or as bayeselo, for that and other programs that make
// ratings from chess games: the names of the players and the result alone, in PGN. Throws std::format_error where the
// standard has no way to write a comment, a position or a tag.
template<>
// NOLINTNEXTLINE(bugprone-std-namespace-modification): permitted by [namespace.std]/2 for a program-defined type
struct std::formatter<ludi::dctl::pdn::game>
{
        using game_style = ludi::dctl::pdn::detail::game_style;

        game_style style = game_style::pdn;

        constexpr auto parse(auto& ctx)
        {
                return ludi::dctl::detail::parse_style(ctx, ludi::dctl::pdn::detail::game_styles, style);
        }

        auto format(ludi::dctl::pdn::game const& g, auto& ctx) const
        {
                auto const text = style == game_style::bayeselo ? ludi::dctl::pdn::detail::to_bayeselo(g) : ludi::dctl::pdn::detail::to_pdn(g);
                return std::ranges::copy(text, ctx.out()).out;
        }
};

#endif // LUDI_DCTL_DETAIL_UI_PDN_FORMAT_HPP
