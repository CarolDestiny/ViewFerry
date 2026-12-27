# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_slider
    include/view_ferry/slider.hpp
    docs/README.md
    docs/zh/README.md
    src/slider.cpp
    src/slider_impl.hpp)
add_library(ViewFerry::slider ALIAS view_ferry_slider)
target_include_directories(view_ferry_slider PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_slider PRIVATE ../control/src)
target_compile_features(view_ferry_slider PUBLIC cxx_std_11)
target_link_libraries(view_ferry_slider PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_slider PRIVATE src/win32/slider_paint.cpp)
    target_link_libraries(view_ferry_slider PRIVATE d2d1)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_slider PRIVATE src/x11_cairo/slider_paint.cpp)
    target_link_libraries(view_ferry_slider PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_slider_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_slider_header_test PRIVATE ViewFerry::slider)
    add_executable(vf_slider_value_test test/value.cpp)
    target_link_libraries(vf_slider_value_test PRIVATE ViewFerry::slider)
    add_test(NAME slider.value COMMAND vf_slider_value_test)
    if(WIN32)
        add_executable(vf_slider_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_slider_lifecycle_test PRIVATE
            ViewFerry::slider ViewFerry::main_windows)
        add_test(NAME slider.lifecycle COMMAND vf_slider_lifecycle_test)
        set_tests_properties(slider.lifecycle PROPERTIES TIMEOUT 10)

        add_executable(vf_slider_interaction_test test/interaction.cpp)
        target_link_libraries(vf_slider_interaction_test PRIVATE
            ViewFerry::slider ViewFerry::main_windows ViewFerry::binding)
        add_test(NAME slider.interaction COMMAND vf_slider_interaction_test)
        set_tests_properties(slider.interaction PROPERTIES TIMEOUT 10)
    elseif(VIEW_FERRY_X11)
        add_executable(vf_slider_x11_test test/x11_interaction.cpp)
        target_link_libraries(vf_slider_x11_test PRIVATE
            ViewFerry::slider ViewFerry::main_windows PkgConfig::ViewFerryX11)
        add_test(NAME slider.x11_interaction COMMAND vf_slider_x11_test)
        set_tests_properties(slider.x11_interaction PROPERTIES TIMEOUT 15)
    endif()
endif()
