//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef CORE_BOARD_SEQUENCE_HPP
#define CORE_BOARD_SEQUENCE_HPP

#include <ludi/dctl/board.hpp>  // basic_board, board, boards, padding
#include <ludi/geom/region.hpp> // rect
#include <tuple>                // tuple

namespace ludi::dctl {

// NOLINTBEGIN(readability-magic-numbers): the sizes of boards
using BoardSequence = std::tuple<
        detail::basic_board<boards::nano>,
        detail::basic_board<boards::micro>,
        detail::basic_board<boards::checkers>,
        detail::basic_board<boards::italian>,
        detail::basic_board<boards::spantsiretti>,
        detail::basic_board<board{.region = ludi::geom::rect(10, 9)}>,
        detail::basic_board<board{.region = ludi::geom::rect(11, 9)}>,
        detail::basic_board<boards::international>,
        detail::basic_board<boards::frisian, padding(boards::frisian, 2)>,
        detail::basic_board<boards::ktar(10, 11)>,
        detail::basic_board<boards::ktar(10, 12)>,
        detail::basic_board<board{.region = ludi::geom::rect(12, 10)}>,
        detail::basic_board<boards::canadian>,
        detail::basic_board<boards::sri_lankan>,
        detail::basic_board<boards::dumm>,
        detail::basic_board<board{.region = ludi::geom::rect(19, 10)}>>;
// NOLINTEND(readability-magic-numbers)

} // namespace ludi::dctl

#endif // CORE_BOARD_SEQUENCE_HPP
