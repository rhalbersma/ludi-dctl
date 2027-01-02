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

# There are no sockets, and no libraries to load.
if(EMSCRIPTEN)
    list(REMOVE_ITEM targets cb_to_hub_bridge.cpp dxp_to_hub_bridge.cpp dxp_line.cpp hub_to_dxp_bridge.cpp)
endif()
# An app has no other programs to start.
if(ANDROID OR IOS)
    list(REMOVE_ITEM targets hub_to_dxp_bridge.cpp)
endif()

foreach(t ${targets})
    cmake_path(GET t STEM target_id)
    add_executable(example.${target_id} ${t})
    target_link_libraries(
        example.${target_id} PRIVATE
        ludi::dctl
        ludi_dctl_test_options
    )
endforeach()

# Boost.Asio takes the sockets of Windows from its own library, which MSVC finds by itself.
if(MINGW)
    target_link_libraries(example.dxp_to_hub_bridge PRIVATE ws2_32 mswsock)
    target_link_libraries(example.dxp_line PRIVATE ws2_32 mswsock)
    target_link_libraries(example.hub_to_dxp_bridge PRIVATE ws2_32 mswsock)
    target_link_options(example.cb_to_hub_bridge PRIVATE -static)
endif()
if(TARGET example.cb_to_hub_bridge)
    target_link_libraries(example.cb_to_hub_bridge PRIVATE ${CMAKE_DL_LIBS})
    # The engine searches in a thread of this program, and some go too deep for the 1 MB that Windows gives one.
    if(MSVC)
        target_link_options(example.cb_to_hub_bridge PRIVATE LINKER:/STACK:8388608)
    elseif(MINGW)
        target_link_options(example.cb_to_hub_bridge PRIVATE LINKER:--stack,8388608)
    endif()
endif()

add_subdirectory(cb)
add_subdirectory(dref)
