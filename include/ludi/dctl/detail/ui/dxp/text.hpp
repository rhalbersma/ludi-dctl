//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_TEXT_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_TEXT_HPP

#include <ludi/dctl/detail/ui/dxp/message.hpp> // max_size
#include <istream>                             // istream
#include <optional>                            // nullopt, optional
#include <string>                              // string
#include <utility>                             // exchange, move

namespace ludi::dctl::dxp::inline layer2 {

// What the protocol has after a message, on a line that adds nothing else.
inline constexpr auto end_mark = '\0';

// Makes texts out of characters, each with a mark at its end. One that is too long to be a message is left out, however long it is.
class assembler
{
        std::string m_text;
        char m_end_mark;

public:
        [[nodiscard]] explicit assembler(char c = end_mark)
                : m_end_mark(c)
        {}

        // Takes the next character, and returns the text that it ends, if any.
        [[nodiscard]] auto take(char c)
                -> std::optional<std::string>
        {
                if (c != m_end_mark) {
                        // One more than fits, by which to know that this is no message.
                        if (m_text.size() <= max_size) {
                                m_text.push_back(c);
                        }
                        return std::nullopt;
                }
                auto text = std::exchange(m_text, {});
                return text.size() <= max_size ? std::optional(std::move(text)) : std::nullopt;
        }
};

// Waits for the next text of a stream, such as the standard input, and returns none once there will be no more. One without a mark
// at its end, where the stream has broken off, does not count.
[[nodiscard]] inline auto read_text(std::istream& stream, char mark = end_mark)
        -> std::optional<std::string>
{
        auto a = assembler(mark);
        for (char c; stream.get(c);) {
                if (auto text = a.take(c); text) {
                        return text;
                }
        }
        return std::nullopt;
}

} // namespace ludi::dctl::dxp::inline layer2

#endif // LUDI_DCTL_DETAIL_UI_DXP_TEXT_HPP
