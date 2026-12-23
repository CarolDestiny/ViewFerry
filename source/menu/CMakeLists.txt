# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_menu
    include/view_ferry/menu.hpp
    src/menu.cpp
    src/menu_impl.hpp
    docs/README.md
    docs/zh/README.md)
add_library(ViewFerry::menu ALIAS view_ferry_menu)
target_include_directories(view_ferry_menu PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_menu PRIVATE ../control/src)
target_compile_features(view_ferry_menu PUBLIC cxx_std_11)
target_link_libraries(view_ferry_menu PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_menu PRIVATE src/win32/menu_paint.cpp)
    target_link_libraries(view_ferry_menu PRIVATE d2d1 dwrite)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_menu_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_menu_header_test PRIVATE ViewFerry::menu)
    add_executable(vf_menu_value_test test/value.cpp)
    target_link_libraries(vf_menu_value_test PRIVATE ViewFerry::menu)
    add_test(NAME menu.value COMMAND vf_menu_value_test)
    if(WIN32)
        add_executable(vf_menu_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_menu_lifecycle_test PRIVATE
            ViewFerry::menu ViewFerry::main_windows)
        add_test(NAME menu.lifecycle COMMAND vf_menu_lifecycle_test)
        set_tests_properties(menu.lifecycle PROPERTIES TIMEOUT 10)
    endif()
endif()
