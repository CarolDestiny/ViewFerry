# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_radio_button
    include/view_ferry/radio_button.hpp
    docs/README.md
    docs/zh/README.md
    src/radio_button.cpp
    src/radio_button_impl.hpp)
add_library(ViewFerry::radio_button ALIAS view_ferry_radio_button)
target_include_directories(view_ferry_radio_button PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_radio_button PRIVATE ../control/src)
target_compile_features(view_ferry_radio_button PUBLIC cxx_std_11)
target_link_libraries(view_ferry_radio_button PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_radio_button PRIVATE src/win32/radio_button_paint.cpp)
    target_link_libraries(view_ferry_radio_button PRIVATE d2d1 dwrite)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_radio_button PRIVATE src/x11_cairo/radio_button_paint.cpp)
    target_link_libraries(view_ferry_radio_button PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_radio_button_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_radio_button_header_test PRIVATE ViewFerry::radio_button)
    add_executable(vf_radio_button_value_test test/value.cpp)
    target_link_libraries(vf_radio_button_value_test PRIVATE ViewFerry::radio_button)
    add_test(NAME radio_button.value COMMAND vf_radio_button_value_test)
    if(WIN32)
        add_executable(vf_radio_button_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_radio_button_lifecycle_test PRIVATE
            ViewFerry::radio_button ViewFerry::main_windows)
        add_test(NAME radio_button.lifecycle COMMAND vf_radio_button_lifecycle_test)
        set_tests_properties(radio_button.lifecycle PROPERTIES TIMEOUT 10)
        add_executable(vf_radio_button_notifications_test test/notifications.cpp)
        target_link_libraries(vf_radio_button_notifications_test PRIVATE
            ViewFerry::radio_button ViewFerry::main_windows)
        add_test(NAME radio_button.notifications
            COMMAND vf_radio_button_notifications_test)
        set_tests_properties(radio_button.notifications PROPERTIES TIMEOUT 15)
    elseif(VIEW_FERRY_X11)
        add_executable(vf_radio_button_x11_test test/x11_interaction.cpp)
        target_link_libraries(vf_radio_button_x11_test PRIVATE
            ViewFerry::radio_button ViewFerry::main_windows PkgConfig::ViewFerryX11)
        add_test(NAME radio_button.x11_interaction COMMAND vf_radio_button_x11_test)
        set_tests_properties(radio_button.x11_interaction PROPERTIES TIMEOUT 15)
    endif()
endif()
