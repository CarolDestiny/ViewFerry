# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_toggle_switch
    include/view_ferry/toggle_switch.hpp
    docs/README.md
    docs/zh/README.md
    src/toggle_switch.cpp
    src/toggle_switch_impl.hpp)
add_library(ViewFerry::toggle_switch ALIAS view_ferry_toggle_switch)
target_include_directories(view_ferry_toggle_switch PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_toggle_switch PRIVATE ../control/src)
target_compile_features(view_ferry_toggle_switch PUBLIC cxx_std_11)
target_link_libraries(view_ferry_toggle_switch PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_toggle_switch PRIVATE src/win32/toggle_switch_paint.cpp)
    target_link_libraries(view_ferry_toggle_switch PRIVATE d2d1)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_toggle_switch PRIVATE src/x11_cairo/toggle_switch_paint.cpp)
    target_link_libraries(view_ferry_toggle_switch PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_toggle_switch_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_toggle_switch_header_test PRIVATE ViewFerry::toggle_switch)
    add_executable(vf_toggle_switch_value_test test/value.cpp)
    target_link_libraries(vf_toggle_switch_value_test PRIVATE ViewFerry::toggle_switch)
    add_test(NAME toggle_switch.value COMMAND vf_toggle_switch_value_test)
    if(WIN32)
        add_executable(vf_toggle_switch_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_toggle_switch_lifecycle_test PRIVATE
            ViewFerry::toggle_switch ViewFerry::main_windows)
        add_test(NAME toggle_switch.lifecycle COMMAND vf_toggle_switch_lifecycle_test)
        set_tests_properties(toggle_switch.lifecycle PROPERTIES TIMEOUT 10)
    elseif(VIEW_FERRY_X11)
        add_executable(vf_toggle_switch_x11_test test/x11_interaction.cpp)
        target_link_libraries(vf_toggle_switch_x11_test PRIVATE
            ViewFerry::toggle_switch ViewFerry::main_windows PkgConfig::ViewFerryX11)
        add_test(NAME toggle_switch.x11_interaction COMMAND vf_toggle_switch_x11_test)
        set_tests_properties(toggle_switch.x11_interaction PROPERTIES TIMEOUT 15)
    endif()
endif()
