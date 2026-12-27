# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_panel
    include/view_ferry/panel.hpp
    docs/README.md
    docs/zh/README.md
    src/panel.cpp
    src/panel_layout.cpp
    src/panel_impl.hpp)
add_library(ViewFerry::panel ALIAS view_ferry_panel)
target_include_directories(view_ferry_panel PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_panel PRIVATE ../control/src)
target_compile_features(view_ferry_panel PUBLIC cxx_std_11)
target_link_libraries(view_ferry_panel PUBLIC ViewFerry::control ViewFerry::layout)
if(VIEW_FERRY_X11)
    target_sources(view_ferry_panel PRIVATE src/x11_cairo/panel_paint.cpp)
    target_link_libraries(view_ferry_panel PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_panel_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_panel_header_test PRIVATE ViewFerry::panel)
    add_executable(vf_panel_behavior_test test/behavior.cpp)
    target_link_libraries(vf_panel_behavior_test PRIVATE ViewFerry::panel)
    add_test(NAME panel.behavior COMMAND vf_panel_behavior_test)
    if(WIN32)
        add_executable(vf_panel_background_test test/background.cpp)
        target_include_directories(vf_panel_background_test PRIVATE ../control/src)
        target_link_libraries(vf_panel_background_test PRIVATE
            ViewFerry::panel ViewFerry::main_windows ViewFerry::scroll_view)
        add_test(NAME panel.background COMMAND vf_panel_background_test)
        set_tests_properties(panel.background PROPERTIES TIMEOUT 15)
    endif()
    if(WIN32 OR VIEW_FERRY_X11)
        add_executable(vf_panel_responsive_test test/responsive.cpp)
        target_link_libraries(vf_panel_responsive_test PRIVATE
            ViewFerry::panel ViewFerry::main_windows)
        add_test(NAME panel.responsive COMMAND vf_panel_responsive_test)
        set_tests_properties(panel.responsive PROPERTIES TIMEOUT 10)
        add_executable(vf_panel_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_panel_lifecycle_test PRIVATE
            ViewFerry::panel ViewFerry::main_windows ViewFerry::label)
        add_test(NAME panel.lifecycle COMMAND vf_panel_lifecycle_test)
        set_tests_properties(panel.lifecycle PROPERTIES TIMEOUT 10)
    endif()
endif()
