//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_HUB_ACTION_HPP
#define LUDI_DCTL_DETAIL_UI_HUB_ACTION_HPP

#include <ludi/dctl/detail/ui/find_action.hpp> // find_action
#include <ludi/dctl/detail/ui/scanner.hpp>     // scanner
#include <ludi/geom/labels/numeric.hpp>        // to_numeric
#include <ludi/geom/point.hpp>                 // point
#include <cstddef>                             // size_t
#include <format>                              // format, format_to
#include <iterator>                            // back_inserter
#include <optional>                            // nullopt, optional
#include <ranges>                              // range_value_t
#include <string>                              // string
#include <string_view>                         // string_view
#include <type_traits>                         // remove_cvref_t
#include <vector>                              // vector

namespace ludi::dctl::hub {

// An action as its first and its last square, and those it captures: 32-28, or 28x19x23.
[[nodiscard]] auto write_action(auto const& a)
        -> std::string
{
        using board_type  = std::remove_cvref_t<decltype(a)>::board_type;
        auto const number = [](auto sq) -> std::size_t { return ludi::geom::to_numeric(board_type::spec, static_cast<ludi::geom::point>(sq)); };

        auto text = std::format("{}{}{}", number(a.from()), a.is_jump() ? 'x' : '-', number(a.dest()));
        for (auto const sq : a.captured_pieces()) {
                std::format_to(std::back_inserter(text), "x{}", number(sq));
        }
        return text;
}

// The action that a text names, out of those a state has; the captured squares come in any order.
template<class Actions>
[[nodiscard]] auto read_action(Actions const& actions, std::string_view text)
        -> std::optional<std::ranges::range_value_t<Actions>>
{
        auto scan            = detail::scanner(text);
        auto const from      = scan.template number<std::size_t>();
        auto const separator = scan.next();
        auto const dest      = scan.template number<std::size_t>();
        if (separator != '-' and separator != 'x') {
                return std::nullopt;
        }
        auto captured = std::vector<std::size_t>();
        while (separator == 'x' and scan.peek() == 'x') {
                scan.next();
                captured.push_back(scan.template number<std::size_t>());
        }
        return scan.empty() ? detail::find_action(actions, from, dest, captured) : std::nullopt;
}

} // namespace ludi::dctl::hub

#endif // LUDI_DCTL_DETAIL_UI_HUB_ACTION_HPP
