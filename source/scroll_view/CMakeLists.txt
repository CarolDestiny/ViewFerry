# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_scroll_view
    include/view_ferry/scroll_view.hpp
    src/scroll_view.cpp
    src/scroll_view_impl.hpp
    docs/README.md
    docs/zh/README.md)
add_library(ViewFerry::scroll_view ALIAS view_ferry_scroll_view)
target_include_directories(view_ferry_scroll_view PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_scroll_view PRIVATE ../control/src)
target_compile_features(view_ferry_scroll_view PUBLIC cxx_std_11)
target_link_libraries(view_ferry_scroll_view PUBLIC ViewFerry::control ViewFerry::layout)
if(WIN32)
    target_sources(view_ferry_scroll_view PRIVATE
        src/scroll_view_focus.cpp
        src/win32/scroll_view_input.cpp
        src/win32/scroll_view_scrollbar.cpp)
    target_link_libraries(view_ferry_scroll_view PRIVATE gdi32)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_scroll_view PRIVATE
        src/scroll_view_focus.cpp
        src/x11_cairo/scroll_view_input.cpp
        src/x11_cairo/scroll_view_scrollbar.cpp)
    target_link_libraries(view_ferry_scroll_view PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_scroll_view_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_scroll_view_header_test PRIVATE ViewFerry::scroll_view)
    add_executable(vf_scroll_view_value_test test/value.cpp)
    target_link_libraries(vf_scroll_view_value_test PRIVATE ViewFerry::scroll_view)
    add_test(NAME scroll_view.value COMMAND vf_scroll_view_value_test)
    if(WIN32)
        add_executable(vf_scroll_view_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_scroll_view_lifecycle_test PRIVATE
            ViewFerry::scroll_view ViewFerry::main_windows)
        add_test(NAME scroll_view.lifecycle COMMAND vf_scroll_view_lifecycle_test)
        add_executable(vf_scroll_view_responsive_test test/responsive.cpp)
        target_link_libraries(vf_scroll_view_responsive_test PRIVATE
            ViewFerry::scroll_view ViewFerry::main_windows)
        add_test(NAME scroll_view.responsive COMMAND vf_scroll_view_responsive_test)
        add_executable(vf_scroll_view_scrollbar_test test/scrollbar.cpp)
        target_link_libraries(vf_scroll_view_scrollbar_test PRIVATE
            ViewFerry::scroll_view ViewFerry::main_windows gdi32)
        add_test(NAME scroll_view.scrollbar COMMAND vf_scroll_view_scrollbar_test)
        add_executable(vf_scroll_view_scroll_repaint_test test/scroll_repaint.cpp)
        target_link_libraries(vf_scroll_view_scroll_repaint_test PRIVATE
            ViewFerry::scroll_view ViewFerry::main_windows ViewFerry::panel
            dwmapi gdi32)
        add_test(NAME scroll_view.scroll_repaint
            COMMAND vf_scroll_view_scroll_repaint_test)
        set_tests_properties(scroll_view.scroll_repaint PROPERTIES RUN_SERIAL TRUE)
        set_tests_properties(scroll_view.lifecycle scroll_view.responsive
            scroll_view.scrollbar scroll_view.scroll_repaint
            PROPERTIES TIMEOUT 10)
    elseif(VIEW_FERRY_X11)
        add_executable(vf_scroll_view_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_scroll_view_lifecycle_test PRIVATE
            ViewFerry::scroll_view ViewFerry::main_windows)
        add_test(NAME scroll_view.lifecycle COMMAND vf_scroll_view_lifecycle_test)
        add_executable(vf_scroll_view_x11_test test/x11.cpp)
        target_link_libraries(vf_scroll_view_x11_test PRIVATE
            ViewFerry::scroll_view ViewFerry::main_windows ViewFerry::panel
            ViewFerry::button PkgConfig::ViewFerryX11)
        add_test(NAME scroll_view.x11 COMMAND vf_scroll_view_x11_test)
        set_tests_properties(scroll_view.lifecycle scroll_view.x11 PROPERTIES TIMEOUT 15)
    endif()
endif()
