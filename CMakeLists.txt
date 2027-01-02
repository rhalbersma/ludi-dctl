#          Copyright Rein Halbersma 2010-2026.
# Distributed under the Boost Software License, Version 1.0.
#    (See accompanying file LICENSE_1_0.txt or copy at
#          http://www.boost.org/LICENSE_1_0.txt)

cmake_minimum_required(VERSION 4.2)
project(
    ludi-dctl
    VERSION 0.2.0
    DESCRIPTION "Draughts and Checkers Template Library"
    # Spelled out: project() expands its arguments before it sets PROJECT_NAME, so ${PROJECT_NAME} here is empty.
    HOMEPAGE_URL "https://github.com/rhalbersma/ludi-dctl"
    LANGUAGES CXX
)

include(GNUInstallDirs)

# Keep every target created by this project in the strictly conforming C++ dialect.
set(CMAKE_CXX_EXTENSIONS OFF)

# Each dependency is taken from an installed package when one is found, and otherwise fetched at a pinned commit.
# A local checkout overrides the pin with -DFETCHCONTENT_SOURCE_DIR_<NAME>=<path>, as for a branch not yet merged.
# SYSTEM keeps their headers out of this project's warnings, as an installed package's already are.
include(FetchContent)

find_package(xstd-ints 0.6.1 CONFIG QUIET)
if(NOT xstd-ints_FOUND)
    FetchContent_Declare(
        xstd-ints
        GIT_REPOSITORY https://github.com/rhalbersma/xstd-ints.git
        GIT_TAG b0c6b678c375109797c7b0eef3ad19eecda20915 # v0.6.1
        SYSTEM
    )
    FetchContent_MakeAvailable(xstd-ints)
endif()

find_package(xstd-misc 0.5.2 CONFIG QUIET)
if(NOT xstd-misc_FOUND)
    FetchContent_Declare(
        xstd-misc
        GIT_REPOSITORY https://github.com/rhalbersma/xstd-misc.git
        GIT_TAG 4672d233e0349a03998030d9e7e9b834f825daaf # v0.5.2
        SYSTEM
    )
    FetchContent_MakeAvailable(xstd-misc)
endif()

find_package(xstd-bits 0.5.0 CONFIG QUIET)
if(NOT xstd-bits_FOUND)
    FetchContent_Declare(
        xstd-bits
        GIT_REPOSITORY https://github.com/rhalbersma/xstd-bits.git
        GIT_TAG 84f07ecf65fbf7a74bb66554931c88f8bba0c69f # v0.5.0
        SYSTEM
    )
    FetchContent_MakeAvailable(xstd-bits)
endif()

find_package(ludi-geom 0.8.0 CONFIG QUIET)
if(NOT ludi-geom_FOUND)
    FetchContent_Declare(
        ludi-geom
        GIT_REPOSITORY https://github.com/rhalbersma/ludi-geom.git
        GIT_TAG 2e07ef6c431a95eab4bc8391b0af05537ca924b2 # v0.8.0
        SYSTEM
    )
    FetchContent_MakeAvailable(ludi-geom)
endif()

find_package(ludi-tree 0.3.1 CONFIG QUIET)
if(NOT ludi-tree_FOUND)
    FetchContent_Declare(
        ludi-tree
        GIT_REPOSITORY https://github.com/rhalbersma/ludi-tree.git
        GIT_TAG 8721b7a0d2ce7bde58ce0b2020a51cb26d0370cd # v0.3.1
        SYSTEM
    )
    FetchContent_MakeAvailable(ludi-tree)
endif()

find_package(Boost 1.92 CONFIG REQUIRED)
find_package(Threads REQUIRED)

add_library(
    ${PROJECT_NAME} INTERFACE
)
# Consumed as ludi::dctl: the package keeps the repository's name (find_package(ludi-dctl)) while the target is a component of one umbrella namespace, as ludi::geom and ludi::tree are. The alias spells what EXPORT_NAME exports, so add_subdirectory and find_package consumers name it alike.
set_target_properties(${PROJECT_NAME} PROPERTIES EXPORT_NAME dctl)
add_library(ludi::dctl ALIAS ${PROJECT_NAME})

target_link_libraries(
    ${PROJECT_NAME} INTERFACE
    Boost::headers
    Threads::Threads
    ludi::geom
    ludi::tree
    xstd::bits
    xstd::ints
    xstd::misc
)

# The standard library of Xcode 16.4 still has std::jthread as experimental.
if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 21)
    target_compile_options(${PROJECT_NAME} INTERFACE -fexperimental-library)
endif()

# Without this flag there are no threads there, though Threads::Threads finds that there are.
if(EMSCRIPTEN)
    target_compile_options(${PROJECT_NAME} INTERFACE -pthread)
    target_link_options(${PROJECT_NAME} INTERFACE -pthread)
endif()

# std::print writes to a Windows console through libstdc++'s experimental library.
if(MINGW)
    target_link_libraries(${PROJECT_NAME} INTERFACE stdc++exp)
endif()

# No target_include_directories: the HEADERS file set adds its base directory to the build interface, and
# install(TARGETS ... FILE_SET) adds the install destination to the install interface.
target_compile_features(
    ${PROJECT_NAME} INTERFACE
    cxx_std_23
)

target_sources(
    ${PROJECT_NAME} INTERFACE
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
        include/ludi/dctl.hpp
        include/ludi/dctl/action.hpp
        include/ludi/dctl/action/action.hpp
        include/ludi/dctl/action/format.hpp
        include/ludi/dctl/board.hpp
        include/ludi/dctl/board/basic_board.hpp
        include/ludi/dctl/board/board.hpp
        include/ludi/dctl/board/direction.hpp
        include/ludi/dctl/board/mask.hpp
        include/ludi/dctl/detail/action/action.hpp
        include/ludi/dctl/detail/action/format.hpp
        include/ludi/dctl/detail/board/basic_board.hpp
        include/ludi/dctl/detail/board/board.hpp
        include/ludi/dctl/detail/board/direction.hpp
        include/ludi/dctl/detail/board/mask.hpp
        include/ludi/dctl/detail/eval/delta.hpp
        include/ludi/dctl/detail/eval/feature.hpp
        include/ludi/dctl/detail/eval/score.hpp
        include/ludi/dctl/detail/eval/weight.hpp
        include/ludi/dctl/detail/game/draw.hpp
        include/ludi/dctl/detail/game/draws.hpp
        include/ludi/dctl/detail/game/goals.hpp
        include/ludi/dctl/detail/game/record.hpp
        include/ludi/dctl/detail/game/setup.hpp
        include/ludi/dctl/detail/game/terminal.hpp
        include/ludi/dctl/detail/game/utility.hpp
        include/ludi/dctl/detail/perft/report.hpp
        include/ludi/dctl/detail/rules/basic_rules.hpp
        include/ludi/dctl/detail/rules/checkers.hpp
        include/ludi/dctl/detail/rules/czech.hpp
        include/ludi/dctl/detail/rules/frisian.hpp
        include/ludi/dctl/detail/rules/international.hpp
        include/ludi/dctl/detail/rules/italian.hpp
        include/ludi/dctl/detail/rules/pool.hpp
        include/ludi/dctl/detail/rules/rules.hpp
        include/ludi/dctl/detail/rules/russian.hpp
        include/ludi/dctl/detail/rules/spanish.hpp
        include/ludi/dctl/detail/rules/thai.hpp
        include/ludi/dctl/detail/rules/type_traits.hpp
        include/ludi/dctl/detail/search/draw.hpp
        include/ludi/dctl/detail/search/iteration.hpp
        include/ludi/dctl/detail/search/limits.hpp
        include/ludi/dctl/detail/search/report.hpp
        include/ludi/dctl/detail/search/score.hpp
        include/ludi/dctl/detail/search/search.hpp
        include/ludi/dctl/detail/search/search_thread.hpp
        include/ludi/dctl/detail/search/table.hpp
        include/ludi/dctl/detail/search/terminal_value.hpp
        include/ludi/dctl/detail/state/color.hpp
        include/ludi/dctl/detail/state/hash.hpp
        include/ludi/dctl/detail/state/most_recently_pushed_king.hpp
        include/ludi/dctl/detail/state/format.hpp
        include/ludi/dctl/detail/state/piece.hpp
        include/ludi/dctl/detail/state/position.hpp
        include/ludi/dctl/detail/state/state.hpp
        include/ludi/dctl/detail/state/position/bwk.hpp
        include/ludi/dctl/detail/state/position/bwke.hpp
        include/ludi/dctl/detail/state/position/c2p2e.hpp
        include/ludi/dctl/detail/state/position/cp22e.hpp
        include/ludi/dctl/detail/state/position/legal.hpp
        include/ludi/dctl/detail/state/position/wpo.hpp
        include/ludi/dctl/detail/transition/builder.hpp
        include/ludi/dctl/detail/transition/container.hpp
        include/ludi/dctl/detail/transition/jumps.hpp
        include/ludi/dctl/detail/transition/king_jumps.hpp
        include/ludi/dctl/detail/transition/king_moves.hpp
        include/ludi/dctl/detail/transition/moves.hpp
        include/ludi/dctl/detail/transition/orientation.hpp
        include/ludi/dctl/detail/transition/pawn_jumps.hpp
        include/ludi/dctl/detail/transition/pawn_moves.hpp
        include/ludi/dctl/detail/transition/raii.hpp
        include/ludi/dctl/detail/transition/successor.hpp
        include/ludi/dctl/detail/transition/successor_generator.hpp
        include/ludi/dctl/detail/transition/tables.hpp
        include/ludi/dctl/detail/ui/basic_token_set.hpp
        include/ludi/dctl/detail/ui/cb/engine.hpp
        include/ludi/dctl/detail/ui/cb/game.hpp
        include/ludi/dctl/detail/ui/cb/host.hpp
        include/ludi/dctl/detail/ui/cb/interface.hpp
        include/ludi/dctl/detail/ui/cb/moves.hpp
        include/ludi/dctl/detail/ui/cb/position.hpp
        include/ludi/dctl/detail/ui/cb/squares.hpp
        include/ludi/dctl/detail/ui/color.hpp
        include/ludi/dctl/detail/ui/diagram.hpp
        include/ludi/dctl/detail/ui/dxp/action.hpp
        include/ludi/dctl/detail/ui/dxp/connection.hpp
        include/ludi/dctl/detail/ui/dxp/engine.hpp
        include/ludi/dctl/detail/ui/dxp/host.hpp
        include/ludi/dctl/detail/ui/dxp/message.hpp
        include/ludi/dctl/detail/ui/dxp/null_modem.hpp
        include/ludi/dctl/detail/ui/dxp/tcp_socket.hpp
        include/ludi/dctl/detail/ui/dxp/text.hpp
        include/ludi/dctl/detail/ui/find_action.hpp
        include/ludi/dctl/detail/ui/hub/action.hpp
        include/ludi/dctl/detail/ui/hub/bridge.hpp
        include/ludi/dctl/detail/ui/hub/engine.hpp
        include/ludi/dctl/detail/ui/hub/game.hpp
        include/ludi/dctl/detail/ui/hub/limits.hpp
        include/ludi/dctl/detail/ui/hub/line.hpp
        include/ludi/dctl/detail/ui/hub/match.hpp
        include/ludi/dctl/detail/ui/hub/player.hpp
        include/ludi/dctl/detail/ui/pdn/action.hpp
        include/ludi/dctl/detail/ui/pdn/format.hpp
        include/ludi/dctl/detail/ui/pdn/game.hpp
        include/ludi/dctl/detail/ui/pdn/game_type.hpp
        include/ludi/dctl/detail/ui/pdn/line.hpp
        include/ludi/dctl/detail/ui/pdn/state.hpp
        include/ludi/dctl/detail/ui/routes.hpp
        include/ludi/dctl/detail/ui/scanner.hpp
        include/ludi/dctl/detail/ui/squares.hpp
        include/ludi/dctl/detail/ui/version.hpp
        include/ludi/dctl/detail/util/hash/map.hpp
        include/ludi/dctl/detail/util/hash/replace.hpp
        include/ludi/dctl/detail/util/format_style.hpp
        include/ludi/dctl/detail/util/statistics.hpp
        include/ludi/dctl/detail/util/stopwatch.hpp
        include/ludi/dctl/detail/util/type_traits.hpp
        include/ludi/dctl/detail/util/units.hpp
        include/ludi/dctl/detail/variant.hpp
        include/ludi/dctl/eval.hpp
        include/ludi/dctl/eval/delta.hpp
        include/ludi/dctl/eval/feature.hpp
        include/ludi/dctl/eval/score.hpp
        include/ludi/dctl/eval/weight.hpp
        include/ludi/dctl/game.hpp
        include/ludi/dctl/game/draws.hpp
        include/ludi/dctl/game/game.hpp
        include/ludi/dctl/game/goals.hpp
        include/ludi/dctl/game/record.hpp
        include/ludi/dctl/game/setup.hpp
        include/ludi/dctl/game/terminal.hpp
        include/ludi/dctl/game/utility.hpp
        include/ludi/dctl/perft.hpp
        include/ludi/dctl/rules.hpp
        include/ludi/dctl/rules/basic_rules.hpp
        include/ludi/dctl/rules/checkers.hpp
        include/ludi/dctl/rules/czech.hpp
        include/ludi/dctl/rules/frisian.hpp
        include/ludi/dctl/rules/international.hpp
        include/ludi/dctl/rules/italian.hpp
        include/ludi/dctl/rules/pool.hpp
        include/ludi/dctl/rules/rules.hpp
        include/ludi/dctl/rules/russian.hpp
        include/ludi/dctl/rules/spanish.hpp
        include/ludi/dctl/rules/thai.hpp
        include/ludi/dctl/rules/type_traits.hpp
        include/ludi/dctl/search.hpp
        include/ludi/dctl/state.hpp
        include/ludi/dctl/state/color.hpp
        include/ludi/dctl/state/hash.hpp
        include/ludi/dctl/state/format.hpp
        include/ludi/dctl/state/piece.hpp
        include/ludi/dctl/state/position.hpp
        include/ludi/dctl/state/state.hpp
        include/ludi/dctl/state/position/bwk.hpp
        include/ludi/dctl/state/position/bwke.hpp
        include/ludi/dctl/state/position/c2p2e.hpp
        include/ludi/dctl/state/position/cp22e.hpp
        include/ludi/dctl/state/position/legal.hpp
        include/ludi/dctl/state/position/wpo.hpp
        include/ludi/dctl/transition.hpp
        include/ludi/dctl/transition/container.hpp
        include/ludi/dctl/transition/detail/basic_stage.hpp
        include/ludi/dctl/transition/detail/predecessor_generator.hpp
        include/ludi/dctl/transition/predecessor.hpp
        include/ludi/dctl/transition/stages.hpp
        include/ludi/dctl/transition/successor.hpp
        include/ludi/dctl/ui/basic_token_set.hpp
        include/ludi/dctl/ui/cb.hpp
        include/ludi/dctl/ui/color.hpp
        include/ludi/dctl/ui/detail/dxp/state.hpp
        include/ludi/dctl/ui/detail/string.hpp
        include/ludi/dctl/ui/diagram.hpp
        include/ludi/dctl/ui/dxp.hpp
        include/ludi/dctl/ui/dxp/state.hpp
        include/ludi/dctl/ui/hub.hpp
        include/ludi/dctl/ui/pdn.hpp
        include/ludi/dctl/ui/pdn/state.hpp
        include/ludi/dctl/ui/string.hpp
        include/ludi/dctl/util/hash/map.hpp
        include/ludi/dctl/util/hash/replace.hpp
        include/ludi/dctl/util/statistics.hpp
        include/ludi/dctl/util/stopwatch.hpp
        include/ludi/dctl/util/type_traits.hpp
        include/ludi/dctl/util/units.hpp
        include/ludi/dctl/util/zobrist/accumulate.hpp
        include/ludi/dctl/variant.hpp
)

# Tests and examples, and their Boost.Test dependency, only exist when ludi-dctl itself is being developed.
if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(test)
        add_subdirectory(example)
    endif()
endif()

# Here the examples have it already, except where the site is built, whose perft page runs on it.
if(PROJECT_IS_TOP_LEVEL AND EMSCRIPTEN)
    set(LUDI_DCTL_BUILD_DREF_DEFAULT ON)
else()
    set(LUDI_DCTL_BUILD_DREF_DEFAULT OFF)
endif()
option(LUDI_DCTL_BUILD_DREF "Build the referee in example/dref, the library ludi_dctl_dref and the program" ${LUDI_DCTL_BUILD_DREF_DEFAULT})
if(LUDI_DCTL_BUILD_DREF AND NOT TARGET ludi_dctl_dref)
    add_subdirectory(example/dref)
endif()

install(
    TARGETS ${PROJECT_NAME}
    EXPORT ${PROJECT_NAME}Targets
    FILE_SET HEADERS
)
install(
    EXPORT ${PROJECT_NAME}Targets
    NAMESPACE ludi::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
)

# Package config and version files, so consumers can locate the installed package with find_package(ludi-dctl CONFIG).
include(CMakePackageConfigHelpers)
configure_package_config_file(
    cmake/${PROJECT_NAME}Config.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
    COMPATIBILITY SameMinorVersion
    ARCH_INDEPENDENT
)
install(
    FILES
        ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
)
