//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UTIL_FORMAT_STYLE_HPP
#define LUDI_DCTL_DETAIL_UTIL_FORMAT_STYLE_HPP

#include <algorithm>   // find
#include <array>       // array
#include <cstddef>     // size_t
#include <format>      // format_error
#include <iterator>    // distance
#include <string_view> // string_view

namespace ludi::dctl::detail {

// Parses a format spec that is the whole name of a style, as in {:fen}. The names are in the order of the enumerators, and
// a spec without one leaves the style as it is.
template<class Style, std::size_t N>
constexpr auto parse_style(auto& ctx, std::array<std::string_view, N> const& names, Style& style)
{
        auto const last = std::ranges::find(ctx, '}');
        auto const name = std::string_view(ctx.begin(), last);
        if (name.empty()) {
                return last;
        }
        auto const it = std::ranges::find(names, name);
        if (it == names.end()) {
                throw std::format_error("a format spec is the name of a style that the type has");
        }
        style = static_cast<Style>(std::ranges::distance(names.begin(), it));
        return last;
}

} // namespace ludi::dctl::detail

#endif // LUDI_DCTL_DETAIL_UTIL_FORMAT_STYLE_HPP
