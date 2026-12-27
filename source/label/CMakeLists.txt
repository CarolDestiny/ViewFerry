# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_label
    include/view_ferry/label.hpp
    docs/README.md
    docs/zh/README.md
    src/label.cpp
    src/label_impl.hpp)
add_library(ViewFerry::label ALIAS view_ferry_label)
target_include_directories(view_ferry_label PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_label PRIVATE ../control/src)
target_compile_features(view_ferry_label PUBLIC cxx_std_11)
target_link_libraries(view_ferry_label PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_label PRIVATE src/win32/label_paint.cpp)
    target_link_libraries(view_ferry_label PRIVATE d2d1 dwrite)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_label PRIVATE
        src/x11_cairo/label_paint.cpp)
    target_link_libraries(view_ferry_label PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_label_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_label_header_test PRIVATE ViewFerry::label)
    add_executable(vf_label_text_test test/text.cpp)
    target_link_libraries(vf_label_text_test PRIVATE ViewFerry::label)
    add_test(NAME label.text COMMAND vf_label_text_test)
    if(WIN32 OR VIEW_FERRY_X11)
        add_executable(vf_label_style_observation_test test/style_observation.cpp)
        target_include_directories(vf_label_style_observation_test PRIVATE ../control/src)
        target_link_libraries(vf_label_style_observation_test PRIVATE
            ViewFerry::label ViewFerry::main_windows)
        add_test(NAME label.style_observation COMMAND vf_label_style_observation_test)
        set_tests_properties(label.style_observation PROPERTIES TIMEOUT 15)
    endif()
    if(WIN32)
        add_executable(vf_label_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_label_lifecycle_test PRIVATE
            ViewFerry::label ViewFerry::main_windows)
        add_test(NAME label.lifecycle COMMAND vf_label_lifecycle_test)
        set_tests_properties(label.lifecycle PROPERTIES TIMEOUT 10)
        add_executable(vf_label_win32_paint_test test/win32_paint.cpp)
        target_include_directories(vf_label_win32_paint_test PRIVATE ../control/src)
        target_link_libraries(vf_label_win32_paint_test PRIVATE
            ViewFerry::label ViewFerry::main_windows d2d1 gdi32)
        add_test(NAME label.win32_paint COMMAND vf_label_win32_paint_test)
        set_tests_properties(label.win32_paint PROPERTIES TIMEOUT 15)
    endif()
endif()
