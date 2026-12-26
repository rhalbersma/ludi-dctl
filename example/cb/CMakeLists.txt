#          Copyright Rein Halbersma 2010-2026.
# Distributed under the Boost Software License, Version 1.0.
#    (See accompanying file LICENSE_1_0.txt or copy at
#          http://www.boost.org/LICENSE_1_0.txt)

# One engine for CheckerBoard per game, ludi_<game>.dll, for its folder of engines. On other platforms there is no
# CheckerBoard, but the libraries build there too.
set(games checkers suicide kingscourt italian pool spanish russian brazilian czech thai)

foreach(game ${games})
    add_library(example.cb.${game} MODULE engine.cpp)
    set_target_properties(example.cb.${game} PROPERTIES PREFIX "" OUTPUT_NAME ludi_${game})
    target_compile_definitions(example.cb.${game} PRIVATE LUDI_DCTL_CB_GAME=${game})
    target_link_libraries(
        example.cb.${game} PRIVATE
        ludi::dctl
        ludi_dctl_test_options
        Threads::Threads
    )
    # The standard library of Xcode 16.4 still has std::jthread as experimental.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 21)
        target_compile_options(example.cb.${game} PRIVATE -fexperimental-library)
    endif()
    if(WIN32)
        target_sources(example.cb.${game} PRIVATE engine.def)
    endif()
    # CheckerBoard does not come with the run-time libraries of MinGW.
    if(MINGW)
        target_link_options(example.cb.${game} PRIVATE -static)
    endif()
endforeach()
