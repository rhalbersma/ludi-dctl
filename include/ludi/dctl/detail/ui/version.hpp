//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_VERSION_HPP
#define LUDI_DCTL_DETAIL_UI_VERSION_HPP

#include <string_view> // string_view

namespace ludi::dctl::detail {

// What the engines say that they are: project(VERSION) in CMakeLists.txt.
inline constexpr auto version = std::string_view("0.1.0");

} // namespace ludi::dctl::detail

#endif // LUDI_DCTL_DETAIL_UI_VERSION_HPP
