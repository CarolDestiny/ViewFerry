# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_check_box
    include/view_ferry/check_box.hpp
    docs/README.md
    docs/zh/README.md
    src/check_box.cpp
    src/check_box_impl.hpp)
add_library(ViewFerry::check_box ALIAS view_ferry_check_box)
target_include_directories(view_ferry_check_box PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_check_box PRIVATE ../control/src)
target_compile_features(view_ferry_check_box PUBLIC cxx_std_11)
target_link_libraries(view_ferry_check_box PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_check_box PRIVATE src/win32/check_box_paint.cpp)
    target_link_libraries(view_ferry_check_box PRIVATE d2d1 dwrite)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_check_box PRIVATE
        src/x11_cairo/check_box_paint.cpp)
    target_link_libraries(view_ferry_check_box PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_check_box_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_check_box_header_test PRIVATE ViewFerry::check_box)
    add_executable(vf_check_box_value_test test/value.cpp)
    target_link_libraries(vf_check_box_value_test PRIVATE ViewFerry::check_box)
    add_test(NAME check_box.value COMMAND vf_check_box_value_test)
    if(WIN32)
        add_executable(vf_check_box_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_check_box_lifecycle_test PRIVATE
            ViewFerry::check_box ViewFerry::main_windows)
        add_test(NAME check_box.lifecycle COMMAND vf_check_box_lifecycle_test)
        set_tests_properties(check_box.lifecycle PROPERTIES TIMEOUT 10)
        add_executable(vf_toggle_notifications_test test/toggle_notifications.cpp)
        target_link_libraries(vf_toggle_notifications_test PRIVATE
            ViewFerry::check_box ViewFerry::toggle_switch ViewFerry::main_windows)
        add_test(NAME check_box.notifications COMMAND vf_toggle_notifications_test)
        add_test(NAME toggle_switch.notifications
            COMMAND vf_toggle_notifications_test toggle_switch)
        set_tests_properties(check_box.notifications toggle_switch.notifications
            PROPERTIES TIMEOUT 15)
    endif()
endif()
