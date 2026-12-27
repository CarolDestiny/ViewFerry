# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_toolbar
    include/view_ferry/toolbar.hpp
    docs/README.md
    docs/zh/README.md
    src/toolbar.cpp
    src/toolbar_impl.hpp)
add_library(ViewFerry::toolbar ALIAS view_ferry_toolbar)
target_include_directories(view_ferry_toolbar PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_toolbar PRIVATE ../control/src)
target_compile_features(view_ferry_toolbar PUBLIC cxx_std_11)
target_link_libraries(view_ferry_toolbar PUBLIC ViewFerry::control ViewFerry::layout)
if(WIN32)
    target_sources(view_ferry_toolbar PRIVATE src/win32/toolbar_paint.cpp)
    target_link_libraries(view_ferry_toolbar PRIVATE d2d1)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_toolbar PRIVATE src/x11_cairo/toolbar_paint.cpp)
    target_link_libraries(view_ferry_toolbar PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_toolbar_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_toolbar_header_test PRIVATE ViewFerry::toolbar)
    add_executable(vf_toolbar_behavior_test test/behavior.cpp)
    target_link_libraries(vf_toolbar_behavior_test PRIVATE ViewFerry::toolbar)
    add_test(NAME toolbar.behavior COMMAND vf_toolbar_behavior_test)
    if(WIN32 OR VIEW_FERRY_X11)
        add_executable(vf_toolbar_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_toolbar_lifecycle_test PRIVATE
            ViewFerry::toolbar ViewFerry::main_windows ViewFerry::label)
        add_test(NAME toolbar.lifecycle COMMAND vf_toolbar_lifecycle_test)
        set_tests_properties(toolbar.lifecycle PROPERTIES TIMEOUT 10)
    endif()
    if(VIEW_FERRY_X11)
        add_executable(vf_toolbar_x11_test test/x11.cpp)
        target_link_libraries(vf_toolbar_x11_test PRIVATE
            ViewFerry::toolbar ViewFerry::main_windows ViewFerry::button
            PkgConfig::ViewFerryX11)
        add_test(NAME toolbar.x11 COMMAND vf_toolbar_x11_test)
        set_tests_properties(toolbar.x11 PROPERTIES TIMEOUT 15)
    endif()
endif()
