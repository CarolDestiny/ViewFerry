# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_tab_view
    include/view_ferry/tab_view.hpp
    docs/README.md
    docs/zh/README.md
    src/tab_view.cpp
    src/tab_view_impl.hpp)
add_library(ViewFerry::tab_view ALIAS view_ferry_tab_view)
target_include_directories(view_ferry_tab_view PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_tab_view PRIVATE ../control/src)
target_compile_features(view_ferry_tab_view PUBLIC cxx_std_11)
target_link_libraries(view_ferry_tab_view PUBLIC ViewFerry::control ViewFerry::layout)
if(WIN32)
    target_sources(view_ferry_tab_view PRIVATE
        src/win32/tab_view_input.cpp
        src/win32/tab_view_paint.cpp)
    target_link_libraries(view_ferry_tab_view PRIVATE d2d1 dwrite)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_tab_view PRIVATE
        src/x11_cairo/tab_view_input.cpp
        src/x11_cairo/tab_view_paint.cpp)
    target_link_libraries(view_ferry_tab_view PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_tab_view_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_tab_view_header_test PRIVATE ViewFerry::tab_view)
    add_executable(vf_tab_view_value_test test/value.cpp)
    target_link_libraries(vf_tab_view_value_test PRIVATE ViewFerry::tab_view)
    add_test(NAME tab_view.value COMMAND vf_tab_view_value_test)
    if(WIN32)
        add_executable(vf_tab_view_selection_test test/selection.cpp)
        target_link_libraries(vf_tab_view_selection_test PRIVATE
            ViewFerry::tab_view ViewFerry::main_windows ViewFerry::label)
        add_test(NAME tab_view.selection COMMAND vf_tab_view_selection_test)
        set_tests_properties(tab_view.selection PROPERTIES TIMEOUT 15)

        add_executable(vf_tab_view_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_tab_view_lifecycle_test PRIVATE
            ViewFerry::tab_view ViewFerry::main_windows ViewFerry::label gdi32)
        add_test(NAME tab_view.lifecycle COMMAND vf_tab_view_lifecycle_test)
        set_tests_properties(tab_view.lifecycle PROPERTIES TIMEOUT 10)
    elseif(VIEW_FERRY_X11)
        add_executable(vf_tab_view_x11_test test/x11.cpp)
        target_link_libraries(vf_tab_view_x11_test PRIVATE
            ViewFerry::tab_view ViewFerry::main_windows ViewFerry::panel
            ViewFerry::button PkgConfig::ViewFerryX11)
        add_test(NAME tab_view.x11 COMMAND vf_tab_view_x11_test)
        set_tests_properties(tab_view.x11 PROPERTIES TIMEOUT 15)
    endif()
endif()
