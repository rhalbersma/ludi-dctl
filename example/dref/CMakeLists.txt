#          Copyright Rein Halbersma 2010-2026.
# Distributed under the Boost Software License, Version 1.0.
#    (See accompanying file LICENSE_1_0.txt or copy at
#          http://www.boost.org/LICENSE_1_0.txt)

# The referee: a game of any variant as one class, for the program dref, the perft page of the site, and a program of another
# project, which fetches Ludi-dctl with LUDI_DCTL_BUILD_DREF and links ludi_dctl_dref.
add_library(
    ludi_dctl_dref STATIC
    game.cpp
    large_boards.cpp
    lettered_boards.cpp
    numbered_boards.cpp
)
# For #include <dref/game.hpp>
target_include_directories(ludi_dctl_dref PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_features(ludi_dctl_dref PUBLIC cxx_std_23)
target_compile_definitions(ludi_dctl_dref PUBLIC LUDI_DCTL_DREF_VERSION="${PROJECT_VERSION}")
# Only to compile it: it starts none of the threads that Ludi-dctl can. With their link options too, the page would have to be
# served with headers that GitHub's pages do not have.
target_link_libraries(ludi_dctl_dref PRIVATE $<COMPILE_ONLY:ludi::dctl>)
# Only when Ludi-dctl itself is being developed
if(TARGET ludi_dctl_test_options)
    target_link_libraries(ludi_dctl_dref PRIVATE $<COMPILE_ONLY:ludi_dctl_test_options>)
endif()

# The component that the Pages workflow builds, and puts beside the scripts of the page:
#   cmake --install build --component site --prefix doc
if(EMSCRIPTEN)
    add_executable(example.dref_module module.cpp)
    target_link_libraries(example.dref_module PRIVATE ludi_dctl_dref)
    target_link_options(
        example.dref_module PRIVATE
        --bind
        --no-entry
        -sMODULARIZE
        -sEXPORT_ES6
        -sALLOW_MEMORY_GROWTH
        -sSTACK_SIZE=1MB
    )
    set_target_properties(example.dref_module PROPERTIES OUTPUT_NAME dref SUFFIX .mjs)
    install(
        FILES
            $<TARGET_FILE:example.dref_module>
            $<TARGET_FILE_DIR:example.dref_module>/dref.wasm
        DESTINATION perft
        COMPONENT site
        EXCLUDE_FROM_ALL
    )
    return()
endif()

add_executable(example.dref main.cpp)
target_link_libraries(example.dref PRIVATE ludi_dctl_dref $<$<BOOL:${MINGW}>:stdc++exp>)
set_target_properties(example.dref PROPERTIES OUTPUT_NAME dref)
if(TARGET ludi_dctl_test_options)
    target_link_libraries(example.dref PRIVATE ludi_dctl_test_options)
endif()
