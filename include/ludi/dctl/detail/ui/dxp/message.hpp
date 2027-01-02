//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_MESSAGE_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_MESSAGE_HPP

#include <algorithm>        // all_of, clamp, find_if, replace_if
#include <charconv>         // from_chars
#include <chrono>           // minutes, seconds
#include <cstddef>          // size_t
#include <format>           // format, format_to
#include <initializer_list> // initializer_list
#include <iterator>         // back_inserter
#include <optional>         // nullopt, optional
#include <string>           // string
#include <string_view>      // string_view
#include <utility>          // move, to_underlying
#include <variant>          // variant, visit
#include <vector>           // vector

// The messages of version 1 of the DamExchange protocol, with its own names for their fields and its own codes in them.
// http://www.mesander.nl/damexchange/edxplg2.htm
namespace ludi::dctl::dxp::inline layer2 {

inline constexpr auto protocol_version    = 1;
inline constexpr auto name_size           = 32UZ;
inline constexpr auto max_size            = 127UZ; // of a message
inline constexpr auto max_thinking_time   = std::chrono::minutes(999);
inline constexpr auto max_number_of_moves = 999;

// What programs ask for. Zero is no limit to some, and no moves at all to others.
inline constexpr auto default_number_of_moves = 75;
inline constexpr auto max_time                = std::chrono::seconds(9'999);

enum class color : char
{
        white = 'W',
        black = 'Z',
};

enum class starting_position : char
{
        normal = 'A',
        given  = 'B',
};

// The initiator asks for a game. Of another version there is nothing else to be read.
// http://www.mesander.nl/damexchange/egamereq.htm
struct gamereq
{
        int version                = protocol_version;
        std::string initiator_name = {}; // NOLINT(readability-redundant-member-init)
        color follower_color       = color::white;
        std::chrono::minutes thinking_time{}; // of each player, for the whole game
        int number_of_moves     = 0;          // of each player, or 0 without a limit
        starting_position start = starting_position::normal;

        // Only for a given start: who is to move, and a character for each square.
        color color_to_move_first = color::white;
        std::string position      = {}; // NOLINT(readability-redundant-member-init)

        [[nodiscard]] friend auto operator==(gamereq const&, gamereq const&) -> bool = default;
};

enum class acceptance_code : char
{
        accepted      = '0',
        other_version = '1',
        not_this_game = '2',
        no_game       = '3',
};

// The follower answers.
// http://www.mesander.nl/damexchange/egameacc.htm
struct gameacc
{
        std::string follower_name  = {}; // NOLINT(readability-redundant-member-init)
        acceptance_code acceptance = acceptance_code::accepted;

        [[nodiscard]] friend auto operator==(gameacc const&, gameacc const&) -> bool = default;
};

// http://www.mesander.nl/damexchange/emove.htm
struct move
{
        std::chrono::seconds time{}; // that it took
        std::size_t from_field                   = 0;
        std::size_t to_field                     = 0;
        std::vector<std::size_t> captured_pieces = {}; // in any order // NOLINT(readability-redundant-member-init)

        [[nodiscard]] friend auto operator==(move const&, move const&) -> bool = default;
};

// How the game ends for the one who says so.
enum class reason_code : char
{
        unknown   = '0',
        i_give_up = '1',
        draw      = '2',
        i_win     = '3',
};

enum class stop_code : char
{
        next_game = '0',
        stop      = '1',
};

// The player to move ends the game, and the other one confirms that.
// http://www.mesander.nl/damexchange/egameend.htm
struct gameend
{
        reason_code reason = reason_code::unknown;
        stop_code stop     = stop_code::next_game;

        [[nodiscard]] friend auto operator==(gameend const&, gameend const&) -> bool = default;
};

// http://www.mesander.nl/damexchange/echat.htm
struct chat
{
        std::string text = {}; // NOLINT(readability-redundant-member-init)

        [[nodiscard]] friend auto operator==(chat const&, chat const&) -> bool = default;
};

// A player wants to go back to where a color was to make its move of a number, the first one being 1.
// http://www.mesander.nl/damexchange/ebackreq.htm
struct backreq
{
        int move_number     = 1;
        color color_to_move = color::white;

        [[nodiscard]] friend auto operator==(backreq const&, backreq const&) -> bool = default;
};

enum class back_code : char
{
        accepted      = '0',
        not_supported = '1',
        declined      = '2',
};

// http://www.mesander.nl/damexchange/ebackacc.htm
struct backacc
{
        back_code acceptance = back_code::accepted;

        [[nodiscard]] friend auto operator==(backacc const&, backacc const&) -> bool = default;
};

using message = std::variant<gamereq, gameacc, move, gameend, chat, backreq, backacc>;

namespace detail {

// Takes the fields of a message off its front. Once one of them is not right, neither is the message.
class fields
{
        std::string_view m_text;
        bool m_is_valid = true;

public:
        [[nodiscard]] explicit fields(std::string_view text) noexcept
                : m_text(text)
        {}

        [[nodiscard]] auto rest() noexcept
                -> std::string_view
        {
                return text(m_text.size());
        }

        [[nodiscard]] auto text(std::size_t size) noexcept
                -> std::string_view
        {
                m_is_valid       = m_is_valid and size <= m_text.size();
                auto const field = m_text.substr(0, size);
                m_text.remove_prefix(field.size());
                return field;
        }

        // A name, without the blanks that fill it up.
        [[nodiscard]] auto name()
                -> std::string
        {
                auto const field = text(name_size);
                return std::string(field.substr(0, field.find_last_not_of(' ') + 1));
        }

        // A number has nothing but digits, up to a last one.
        template<class T = int>
        [[nodiscard]] auto number(std::size_t size, T max)
                -> T
        {
                auto const field = text(size);
                auto value       = T();
                std::from_chars(field.data(), field.data() + field.size(), value);
                m_is_valid = m_is_valid and value <= max and std::ranges::all_of(field, [](char c) -> bool { return '0' <= c and c <= '9'; });
                return value;
        }

        // One out of a few characters, and the first of them where it is none.
        template<class Enum>
        [[nodiscard]] auto code(std::initializer_list<Enum> codes)
                -> Enum
        {
                auto const field = text(1);
                auto const it    = std::ranges::find_if(codes, [&](Enum e) -> bool { return field.starts_with(std::to_underlying(e)); });
                m_is_valid       = m_is_valid and it != codes.end();
                return it != codes.end() ? *it : *codes.begin();
        }

        [[nodiscard]] auto is_valid() const noexcept
                -> bool
        {
                return m_is_valid and m_text.empty();
        }
};

[[nodiscard]] inline auto write_name(std::string_view name)
        -> std::string
{
        auto text = std::string(name);
        text.resize(name_size, ' ');
        return text;
}

[[nodiscard]] inline auto read_color(fields& f)
        -> color
{
        return f.code({color::white, color::black});
}

[[nodiscard]] inline auto read_gamereq(fields& f)
        -> gamereq
{
        constexpr auto max_version = 99;

        auto m = gamereq{.version = f.number(2, max_version)};
        if (m.version != protocol_version) {
                static_cast<void>(f.rest());
                return m;
        }
        m.initiator_name  = f.name();
        m.follower_color  = read_color(f);
        m.thinking_time   = std::chrono::minutes(f.number(3, max_thinking_time.count()));
        m.number_of_moves = f.number(3, max_number_of_moves);
        m.start           = f.code({starting_position::normal, starting_position::given});
        if (m.start == starting_position::given) {
                m.color_to_move_first = read_color(f);
                m.position            = f.rest();
        }
        return m;
}

[[nodiscard]] inline auto read_gameacc(fields& f)
        -> gameacc
{
        auto name = f.name();
        using enum acceptance_code;
        return {.follower_name = std::move(name), .acceptance = f.code({accepted, other_version, not_this_game, no_game})};
}

[[nodiscard]] inline auto read_move(fields& f)
        -> move
{
        constexpr auto max_number = 99UZ;

        auto m                     = move{.time = std::chrono::seconds(f.number(4, max_time.count()))};
        m.from_field               = f.number(2, max_number);
        m.to_field                 = f.number(2, max_number);
        auto const number_captured = f.number(2, max_number);
        for (auto i = 0UZ; i < number_captured; ++i) {
                m.captured_pieces.push_back(f.number(2, max_number));
        }
        return m;
}

[[nodiscard]] inline auto read_gameend(fields& f)
        -> gameend
{
        auto const reason = [&] -> reason_code {
                using enum reason_code;
                return f.code({unknown, i_give_up, draw, i_win});
        }();
        return {.reason = reason, .stop = f.code({stop_code::next_game, stop_code::stop})};
}

[[nodiscard]] inline auto read_backreq(fields& f)
        -> backreq
{
        auto const number = f.number(3, max_number_of_moves);
        return {.move_number = number, .color_to_move = read_color(f)};
}

[[nodiscard]] inline auto read_backacc(fields& f)
        -> backacc
{
        using enum back_code;
        return {.acceptance = f.code({accepted, not_supported, declined})};
}

// What does not fit in a field is cut off.
struct writer
{
        [[nodiscard]] auto operator()(gamereq const& m) const
                -> std::string
        {
                auto text = std::format(
                        "R{:02}{}{}{:03}{:03}{}", m.version, write_name(m.initiator_name), std::to_underlying(m.follower_color),
                        std::clamp(m.thinking_time, std::chrono::minutes::zero(), max_thinking_time).count(),
                        std::clamp(m.number_of_moves, 0, max_number_of_moves), std::to_underlying(m.start)
                );
                if (m.start == starting_position::given) {
                        text += std::to_underlying(m.color_to_move_first);
                        text += m.position;
                }
                return text;
        }

        [[nodiscard]] auto operator()(gameacc const& m) const
                -> std::string
        {
                return std::format("A{}{}", write_name(m.follower_name), std::to_underlying(m.acceptance));
        }

        [[nodiscard]] auto operator()(move const& m) const
                -> std::string
        {
                auto const time = std::clamp(m.time, std::chrono::seconds::zero(), max_time);
                auto text       = std::format("M{:04}{:02}{:02}{:02}", time.count(), m.from_field, m.to_field, m.captured_pieces.size());
                for (auto const field : m.captured_pieces) {
                        std::format_to(std::back_inserter(text), "{:02}", field);
                }
                return text;
        }

        [[nodiscard]] auto operator()(gameend const& m) const
                -> std::string
        {
                return std::format("E{}{}", std::to_underlying(m.reason), std::to_underlying(m.stop));
        }

        // Only ASCII goes, and no null character, which ends a message.
        [[nodiscard]] auto operator()(chat const& m) const
                -> std::string
        {
                constexpr auto max_ascii = 0x7FU;

                auto text = "C" + m.text.substr(0, max_size - 1);
                std::ranges::replace_if(text, [](char c) -> bool { return c == '\0' or static_cast<unsigned char>(c) > max_ascii; }, '?');
                return text;
        }

        [[nodiscard]] auto operator()(backreq const& m) const
                -> std::string
        {
                return std::format("B{:03}{}", m.move_number, std::to_underlying(m.color_to_move));
        }

        [[nodiscard]] auto operator()(backacc const& m) const
                -> std::string
        {
                return std::format("K{}", std::to_underlying(m.acceptance));
        }
};

} // namespace detail

// The message that a text is, without the null character that ends it, or nullopt where it is none.
[[nodiscard]] inline auto read_message(std::string_view text)
        -> std::optional<message>
{
        auto f          = detail::fields(text);
        auto const read = [&] -> std::optional<message> {
                switch (auto const header = f.text(1); header.empty() ? '\0' : header.front()) {
                        case 'R':
                                return detail::read_gamereq(f);
                        case 'A':
                                return detail::read_gameacc(f);
                        case 'M':
                                return detail::read_move(f);
                        case 'E':
                                return detail::read_gameend(f);
                        case 'C':
                                return chat{.text = std::string(f.rest())};
                        case 'B':
                                return detail::read_backreq(f);
                        case 'K':
                                return detail::read_backacc(f);
                        default:
                                return std::nullopt;
                }
        };
        auto const result = read();
        return f.is_valid() ? result : std::nullopt;
}

[[nodiscard]] inline auto write_message(message const& m)
        -> std::string
{
        return std::visit(detail::writer(), m);
}

} // namespace ludi::dctl::dxp::inline layer2

#endif // LUDI_DCTL_DETAIL_UI_DXP_MESSAGE_HPP
