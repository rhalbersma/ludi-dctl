#          Copyright Rein Halbersma 2010-2026.
# Distributed under the Boost Software License, Version 1.0.
#    (See accompanying file LICENSE_1_0.txt or copy at
#          http://www.boost.org/LICENSE_1_0.txt)

set(current_source_dir ${CMAKE_CURRENT_SOURCE_DIR})
file(
    GLOB targets
    CONFIGURE_DEPENDS
    RELATIVE ${current_source_dir}
    ${current_source_dir}/*.cpp
)

find_package(Threads REQUIRED)

# There are no sockets, and no libraries to load.
if(EMSCRIPTEN)
    list(REMOVE_ITEM targets cb_bridge.cpp dxp.cpp dxp_bridge.cpp)
endif()

foreach(t ${targets})
    cmake_path(GET t STEM target_id)
    add_executable(example.${target_id} ${t})
    target_link_libraries(
        example.${target_id} PRIVATE
        ludi::dctl
        ludi_dctl_test_options
        Threads::Threads
    )
    # The standard library of Xcode 16.4 still has std::jthread as experimental.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 21)
        target_compile_options(example.${target_id} PRIVATE -fexperimental-library)
    endif()
endforeach()

# Boost.Asio takes the sockets of Windows from its own library, which MSVC finds by itself.
if(MINGW)
    target_link_libraries(example.dxp PRIVATE ws2_32 mswsock)
    target_link_libraries(example.dxp_bridge PRIVATE ws2_32 mswsock)
    target_link_options(example.cb_bridge PRIVATE -static)
endif()
if(TARGET example.cb_bridge)
    target_link_libraries(example.cb_bridge PRIVATE ${CMAKE_DL_LIBS})
endif()

add_subdirectory(cb)
