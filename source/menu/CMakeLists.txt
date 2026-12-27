# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_menu
    include/view_ferry/menu.hpp
    include/view_ferry/context_menu.hpp
    src/menu.cpp
    src/menu_impl.hpp
    src/menu_items.hpp
    docs/README.md
    docs/context_menu.md
    docs/zh/README.md
    docs/zh/context_menu.md)
add_library(ViewFerry::menu ALIAS view_ferry_menu)
target_include_directories(view_ferry_menu PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_menu PRIVATE ../control/src)
target_compile_features(view_ferry_menu PUBLIC cxx_std_11)
target_link_libraries(view_ferry_menu PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_menu PRIVATE
        src/win32/context_menu.cpp
        src/win32/menu_paint.cpp)
    target_link_libraries(view_ferry_menu PRIVATE comctl32 d2d1 dwrite)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_menu PRIVATE
        src/x11_cairo/context_menu.cpp
        src/x11_cairo/menu_paint.cpp)
    target_link_libraries(view_ferry_menu PRIVATE
        PkgConfig::ViewFerryX11 Threads::Threads)
else()
    target_sources(view_ferry_menu PRIVATE src/context_menu.cpp)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_menu_header_test OBJECT
        test/public_header.cpp test/context_menu_header.cpp)
    target_link_libraries(vf_menu_header_test PRIVATE ViewFerry::menu)
    add_executable(vf_menu_value_test test/value.cpp)
    target_link_libraries(vf_menu_value_test PRIVATE ViewFerry::menu)
    add_test(NAME menu.value COMMAND vf_menu_value_test)
    add_executable(vf_context_menu_value_test test/context_menu_value.cpp)
    target_link_libraries(vf_context_menu_value_test PRIVATE ViewFerry::menu)
    add_test(NAME context_menu.value COMMAND vf_context_menu_value_test)
    if(WIN32)
        add_executable(vf_context_menu_interaction_test
            test/context_menu_interaction.cpp)
        target_link_libraries(vf_context_menu_interaction_test PRIVATE
            ViewFerry::menu ViewFerry::main_windows)
        add_test(NAME context_menu.interaction
            COMMAND vf_context_menu_interaction_test)
        set_tests_properties(context_menu.interaction PROPERTIES TIMEOUT 20)
        add_executable(vf_menu_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_menu_lifecycle_test PRIVATE
            ViewFerry::menu ViewFerry::main_windows)
        add_test(NAME menu.lifecycle COMMAND vf_menu_lifecycle_test)
        set_tests_properties(menu.lifecycle PROPERTIES TIMEOUT 10)
    elseif(VIEW_FERRY_X11)
        add_executable(vf_menu_x11_test test/x11.cpp)
        target_link_libraries(vf_menu_x11_test PRIVATE ViewFerry::menu
            ViewFerry::main_windows PkgConfig::ViewFerryX11)
        add_test(NAME menu.x11 COMMAND vf_menu_x11_test)
        add_executable(vf_context_menu_x11_test test/context_menu_x11.cpp)
        target_link_libraries(vf_context_menu_x11_test PRIVATE
            ViewFerry::menu ViewFerry::main_windows PkgConfig::ViewFerryX11)
        add_test(NAME context_menu.x11 COMMAND vf_context_menu_x11_test)
        add_test(NAME context_menu.x11_contract
            COMMAND vf_context_menu_x11_test --contract)
        set_tests_properties(menu.x11 context_menu.x11 context_menu.x11_contract
            PROPERTIES TIMEOUT 15)
    endif()
endif()
