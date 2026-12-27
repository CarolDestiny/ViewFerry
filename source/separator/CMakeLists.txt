# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_separator
    include/view_ferry/separator.hpp
    docs/README.md
    docs/zh/README.md
    src/separator.cpp
    src/separator_impl.hpp)
add_library(ViewFerry::separator ALIAS view_ferry_separator)
target_include_directories(view_ferry_separator PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_separator PRIVATE ../control/src)
target_compile_features(view_ferry_separator PUBLIC cxx_std_11)
target_link_libraries(view_ferry_separator PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_separator PRIVATE src/win32/separator_paint.cpp)
    target_link_libraries(view_ferry_separator PRIVATE d2d1)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_separator PRIVATE src/x11_cairo/separator_paint.cpp)
    target_link_libraries(view_ferry_separator PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_separator_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_separator_header_test PRIVATE ViewFerry::separator)
    add_executable(vf_separator_value_test test/orientation.cpp)
    target_link_libraries(vf_separator_value_test PRIVATE ViewFerry::separator)
    add_test(NAME separator.orientation COMMAND vf_separator_value_test)
    if(WIN32 OR VIEW_FERRY_X11)
        add_executable(vf_separator_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_separator_lifecycle_test PRIVATE
            ViewFerry::separator ViewFerry::main_windows)
        add_test(NAME separator.lifecycle COMMAND vf_separator_lifecycle_test)
        set_tests_properties(separator.lifecycle PROPERTIES TIMEOUT 10)
    endif()
endif()
