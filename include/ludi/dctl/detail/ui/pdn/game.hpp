#ifndef LUDI_DCTL_DETAIL_UI_PDN_GAME_HPP
#define LUDI_DCTL_DETAIL_UI_PDN_GAME_HPP

//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include <algorithm>    // count, find, find_if, min
#include <array>        // array
#include <charconv>     // from_chars
#include <cstddef>      // size_t
#include <format>       // format
#include <optional>     // nullopt, optional
#include <stdexcept>    // invalid_argument
#include <string>       // string
#include <string_view>  // string_view
#include <system_error> // errc
#include <utility>      // move
#include <variant>      // get_if, variant
#include <vector>       // vector

// The games of a file as text, which knows of no rules: whether an action can be played is up to the variant.
// https://wiegerw.github.io/pdn/pdf/pdn_standard.pdf, chapter 4
namespace ludi::dctl::pdn {

// The square brackets of a game: [Event "FMJD World Championship"].
struct tag
{
        std::string name;
        std::string value;

        [[nodiscard]] friend auto operator==(tag const&, tag const&) -> bool = default;
};

// As in 23. or, for the second side of a turn, 23...
struct turn
{
        int number     = 0;
        bool is_second = false;

        [[nodiscard]] friend auto operator==(turn const&, turn const&) -> bool = default;
};

// An action as it is written, without white space, and with a strength such as !? or (?) where it has one.
struct ply
{
        std::optional<pdn::turn> turn = {}; // NOLINT(readability-redundant-member-init)
        std::string action;
        std::string strength = {}; // NOLINT(readability-redundant-member-init)

        [[nodiscard]] friend auto operator==(ply const&, ply const&) -> bool = default;
};

// Between braces, where it may have commands such as [%clk 1:55:21].
struct comment
{
        std::string text;

        [[nodiscard]] friend auto operator==(comment const&, comment const&) -> bool = default;
};

// A numeric annotation glyph, as in $1.
struct glyph
{
        int number = 0;

        [[nodiscard]] friend auto operator==(glyph const&, glyph const&) -> bool = default;
};

// Another position from here on, between slashes: /FEN "W:W31-50:B1-20"/.
struct change
{
        std::string text;

        [[nodiscard]] friend auto operator==(change const&, change const&) -> bool = default;
};

struct item;

// What might have been played in place of the action before, between parentheses.
struct variation
{
        std::vector<item> items;

        friend auto operator==(variation const&, variation const&) -> bool;
};

struct item
{
        std::variant<ply, comment, glyph, change, variation> value;

        [[nodiscard]] friend auto operator==(item const&, item const&) -> bool = default;
};

[[nodiscard]] inline auto operator==(variation const& a, variation const& b)
        -> bool
{
        return a.items == b.items;
}

struct game
{
        std::vector<tag> tags   = {}; // NOLINT(readability-redundant-member-init)
        std::vector<item> items = {}; // NOLINT(readability-redundant-member-init)
        std::string result      = {}; // at the end of the game, not that of the tag; empty where it has none // NOLINT(readability-redundant-member-init)

        // The value of a tag, or nullopt where the game does not have it.
        [[nodiscard]] auto find(std::string_view name) const
                -> std::optional<std::string_view>
        {
                auto const it = std::ranges::find(tags, name, &tag::name);
                return it != tags.end() ? std::optional<std::string_view>(it->value) : std::nullopt;
        }

        [[nodiscard]] friend auto operator==(game const&, game const&) -> bool = default;
};

namespace detail {

// The results that may end a game, with the unfinished one last.
inline constexpr auto results = std::array<std::string_view, 8>{"1/2-1/2", "1-0", "0-1", "2-0", "1-1", "0-2", "0-0", "*"};

[[nodiscard]] constexpr auto is_digit(char ch) noexcept
        -> bool
{
        return '0' <= ch and ch <= '9';
}

// Reads the games of a text along the reading grammar of the standard.
class games_reader
{
        static constexpr auto space      = std::string_view(" \t\n\v\f\r");
        static constexpr auto strength   = std::string_view("!?");
        static constexpr auto max_nested = 64; // variations

        std::string_view m_all;
        std::string_view m_text; // the rest of it

        [[noreturn]] void fail(std::string_view message) const
        {
                auto const done = m_all.substr(0, m_all.size() - m_text.size());
                throw std::invalid_argument(std::format("line {}: {}", 1 + std::ranges::count(done, '\n'), message));
        }

        [[nodiscard]] auto peek() const noexcept
                -> char
        {
                return m_text.empty() ? '\0' : m_text.front();
        }

        auto take(std::size_t n)
                -> std::string_view
        {
                auto const result = m_text.substr(0, n);
                m_text.remove_prefix(result.size());
                return result;
        }

        [[nodiscard]] auto accept(std::string_view word)
                -> bool
        {
                if (not m_text.starts_with(word)) {
                        return false;
                }
                m_text.remove_prefix(word.size());
                return true;
        }

        // White space, and lines from a percent sign on.
        void skip()
        {
                while (true) {
                        take(m_text.find_first_not_of(space));
                        if (peek() != '%') {
                                return;
                        }
                        take(m_text.find('\n'));
                }
        }

        // The text up to a character, and past it.
        [[nodiscard]] auto read_until(char last, std::string_view message)
                -> std::string
        {
                auto const n = m_text.find(last);
                if (n == std::string_view::npos) {
                        fail(message);
                }
                auto result = std::string(take(n));
                take(1);
                return result;
        }

        [[nodiscard]] auto read_digits()
                -> std::string_view
        {
                return take(static_cast<std::size_t>(std::ranges::find_if(m_text, [](char ch) -> bool { return not is_digit(ch); }) - m_text.begin()));
        }

        [[nodiscard]] auto to_number(std::string_view digits) const
                -> int
        {
                auto result            = 0;
                auto const [last, err] = std::from_chars(digits.data(), digits.data() + digits.size(), result);
                if (err != std::errc() or last != digits.data() + digits.size()) {
                        fail("a number is missing, or too large");
                }
                return result;
        }

        // A result, which is no action either, such as 1-10 after 1-1.
        [[nodiscard]] auto read_result()
                -> std::string_view
        {
                for (auto const r : results) {
                        if (m_text.starts_with(r) and (r == "*" or m_text.size() == r.size() or not is_digit(m_text[r.size()]))) {
                                return take(r.size());
                        }
                }
                return {};
        }

        [[nodiscard]] auto read_tag()
                -> tag
        {
                skip();
                auto const n = m_text.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_");
                auto result  = tag{.name = std::string(take(n)), .value = {}};
                if (result.name.empty() or result.name.front() < 'A' or 'Z' < result.name.front()) {
                        fail("a tag has a name that starts with a capital");
                }
                skip();
                if (not accept("\"")) {
                        fail("a tag has a value between quotes");
                }
                while (peek() != '"') {
                        if (m_text.empty()) {
                                fail("the value of a tag does not end");
                        }
                        // Only a quote is escaped: any other backslash is itself.
                        result.value += accept("\\\"") ? '"' : take(1).front();
                }
                take(1);
                skip();
                if (not accept("]")) {
                        fail("a tag ends after its value");
                }
                return result;
        }

        [[nodiscard]] auto read_square()
                -> std::string
        {
                constexpr auto max_digits = 2UZ;

                auto result = std::string();
                if ('a' <= peek() and peek() <= 'z') {
                        result += take(1);
                }
                auto const digits = read_digits();
                if (digits.empty() or max_digits < digits.size()) {
                        fail("an action has a square before and after each separator");
                }
                return result += digits.substr(digits.size() == max_digits and digits.front() == '0' ? 1 : 0);
        }

        [[nodiscard]] auto read_strength()
                -> std::string_view
        {
                auto const is_enclosed = peek() == '(';
                auto const first       = is_enclosed ? 1UZ : 0UZ;
                auto const last        = std::min(m_text.find_first_not_of(strength, std::min(first, m_text.size())), m_text.size());
                if (last == first) {
                        return {};
                }
                if (not is_enclosed) {
                        return take(last);
                }
                return last < m_text.size() and m_text[last] == ')' ? take(last + 1) : std::string_view();
        }

        // The squares of an action may have spaces between them, and those by letter no separator.
        [[nodiscard]] auto read_ply(std::optional<turn> t)
                -> ply
        {
                auto result         = ply{.turn = t, .action = read_square(), .strength = {}};
                auto num_squares    = 1;
                auto num_separators = std::array<int, 2>(); // of a move and of a capture
                auto const is_named = not is_digit(result.action.front());
                while (true) {
                        auto const rest = m_text;
                        skip();
                        auto const ch = peek();
                        if (ch == '-' or ch == 'x' or ch == ':') {
                                ++num_separators.at(ch == '-' ? 0 : 1);
                                result.action += take(1);
                                skip();
                        } else if (m_text = rest; not is_named or num_squares != 1 or is_digit(peek()) or peek() < 'a' or 'z' < peek()) {
                                break;
                        }
                        result.action += read_square();
                        ++num_squares;
                }
                if (num_squares == 1 or 1 < num_separators.front() or (num_separators.front() != 0 and num_separators.back() != 0)) {
                        fail("an action is a move between two squares, or a capture between two or more");
                }
                skip();
                result.strength = read_strength();
                return result;
        }

        [[nodiscard]] auto is_turn() const
                -> bool
        {
                auto const n = m_text.find_first_not_of("0123456789");
                return n != 0 and n != std::string_view::npos and m_text[n] == '.';
        }

        [[nodiscard]] auto read_turn()
                -> turn
        {
                auto const number = to_number(read_digits());
                auto const second = accept("...");
                if (not second) {
                        take(1);
                }
                return {.number = number, .is_second = second};
        }

        // Up to the end of the game or of the variation.
        [[nodiscard]] auto read_items(int depth) // NOLINT(misc-no-recursion): variations are nested
                -> std::vector<item>
        {
                auto result = std::vector<item>();
                auto t      = std::optional<turn>();
                auto is_due = false; // an action, after a number
                while (true) {
                        skip();
                        if (accept("...")) {
                                // An action that is not known, by the first side where another one follows.
                                if (t) {
                                        t->is_second = true;
                                }
                                is_due = false;
                                continue;
                        }
                        if (is_turn()) {
                                if (is_due) {
                                        fail("a number has an action after it");
                                }
                                t      = read_turn();
                                is_due = true;
                                continue;
                        }
                        auto const ch = peek();
                        if (ch == '{') {
                                take(1);
                                result.push_back({comment{read_until('}', "a comment does not end")}});
                        } else if (ch == '$') {
                                take(1);
                                result.push_back({glyph{to_number(read_digits())}});
                        } else if (ch == '/') {
                                take(1);
                                result.push_back({change{read_until('/', "a position between slashes does not end")}});
                        } else if (ch == '(') {
                                take(1);
                                result.push_back({read_variation(depth)});
                        } else if (auto const rest = m_text; (is_digit(ch) or ('a' <= ch and ch <= 'z')) and read_result().empty()) {
                                result.push_back({read_ply(t)});
                                t.reset();
                                is_due = false;
                        } else {
                                m_text = rest;
                                if (is_due) {
                                        fail("a number has an action after it");
                                }
                                return result;
                        }
                }
        }

        [[nodiscard]] auto read_variation(int depth) // NOLINT(misc-no-recursion): variations are nested
                -> variation
        {
                if (depth == max_nested) {
                        fail("the variations are nested too deep");
                }
                auto result = variation{read_items(depth + 1)};
                if (not accept(")")) {
                        fail("a variation does not end");
                }
                if (result.items.empty()) {
                        fail("a variation is empty");
                }
                return result;
        }

public:
        explicit games_reader(std::string_view text) noexcept
                : m_all(text)
                , m_text(text)
        {
                static_cast<void>(accept("\xEF\xBB\xBF")); // the byte order mark of UTF-8
        }

        [[nodiscard]] auto operator()()
                -> std::vector<game>
        {
                auto result       = std::vector<game>();
                auto is_separated = true;
                for (skip(); not m_text.empty(); skip()) {
                        if (not is_separated) {
                                fail("a game ends with its result or an asterisk before the next begins");
                        }
                        auto g = game();
                        while (accept("[")) {
                                g.tags.push_back(read_tag());
                                skip();
                        }
                        g.items = read_items(0);
                        if (g.tags.empty() and g.items.empty()) {
                                fail("a game has a tag or an action");
                        }
                        g.result     = read_result();
                        is_separated = not g.result.empty();
                        result.push_back(std::move(g));
                }
                return result;
        }
};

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
                        throw std::invalid_argument(std::format("a comment or a position cannot have a {} in it", last));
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

} // namespace detail

// Reads every game of a file. It is generous where the standard is: a game may end with a result as well as an asterisk,
// squares may have leading zeros and actions spaces, which it leaves out. Throws std::invalid_argument, with the line, where the text is no PDN.
[[nodiscard]] inline auto read_games(std::string_view text)
        -> std::vector<game>
{
        return detail::games_reader(text)();
}

// Writes a game with an asterisk at its end, whatever its result, which the standard has in a tag alone.
// Throws std::invalid_argument where the standard has no way to write a comment, a position or a tag.
[[nodiscard]] inline auto write_game(game const& g)
        -> std::string
{
        auto text = std::string();
        for (auto const& t : g.tags) {
                if (t.value.ends_with('\\')) {
                        throw std::invalid_argument("the value of a tag cannot end with a backslash, which would escape the quote after it");
                }
                text += '[' + t.name + " \"";
                for (auto const ch : t.value) {
                        text += ch == '"' ? std::string("\\\"") : std::string(1, ch);
                }
                text += "\"]\n";
        }
        auto writer = detail::items_writer();
        writer.items(g.items);
        writer.word("*");
        return text + std::move(writer).str() + "\n\n";
}

} // namespace ludi::dctl::pdn

#endif // LUDI_DCTL_DETAIL_UI_PDN_GAME_HPP
