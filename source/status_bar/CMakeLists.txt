# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_status_bar
    include/view_ferry/status_bar.hpp
    docs/README.md
    docs/zh/README.md
    src/status_bar.cpp
    src/status_bar_impl.hpp)
add_library(ViewFerry::status_bar ALIAS view_ferry_status_bar)
target_include_directories(view_ferry_status_bar PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_status_bar PRIVATE ../control/src)
target_compile_features(view_ferry_status_bar PUBLIC cxx_std_11)
target_link_libraries(view_ferry_status_bar PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_status_bar PRIVATE src/win32/status_bar_paint.cpp)
    target_link_libraries(view_ferry_status_bar PRIVATE d2d1 dwrite)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_status_bar PRIVATE src/x11_cairo/status_bar_paint.cpp)
    target_link_libraries(view_ferry_status_bar PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_status_bar_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_status_bar_header_test PRIVATE ViewFerry::status_bar)
    add_executable(vf_status_bar_value_test test/value.cpp)
    target_link_libraries(vf_status_bar_value_test PRIVATE ViewFerry::status_bar)
    add_test(NAME status_bar.value COMMAND vf_status_bar_value_test)
    if(WIN32 OR VIEW_FERRY_X11)
        add_executable(vf_status_bar_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_status_bar_lifecycle_test PRIVATE
            ViewFerry::status_bar ViewFerry::main_windows)
        add_test(NAME status_bar.lifecycle COMMAND vf_status_bar_lifecycle_test)
        set_tests_properties(status_bar.lifecycle PROPERTIES TIMEOUT 10)
    endif()
endif()
