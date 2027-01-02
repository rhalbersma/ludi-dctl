//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "game.hpp"
#include <algorithm>   // find_if
#include <span>        // span
#include <string_view> // string_view
#include <vector>      // vector

namespace dref {

// Here for the sake of the virtual table, which then is in one place.
game::~game() = default;

auto all_variants()
        -> std::span<entry const>
{
        static auto const all = [] -> std::vector<entry> {
                auto result = std::vector<entry>();
                for (auto const part : {large_boards(), numbered_boards(), lettered_boards()}) {
                        result.insert(result.end(), part.begin(), part.end());
                }
                return result;
        }();
        return all;
}

auto find_variant(std::string_view name)
        -> entry const*
{
        if (name.empty()) {
                return nullptr; // which would be the alias of any variant without one
        }
        auto const all = all_variants();
        auto const it  = std::ranges::find_if(all, [&](entry const& e) -> bool { return name == e.name or name == e.hub_name or name == e.alias; });
        return it == all.end() ? nullptr : &*it;
}

} // namespace dref
