# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_button
    include/view_ferry/button.hpp
    docs/README.md
    docs/zh/README.md
    src/button.cpp
    src/button_impl.hpp
    src/button_input.cpp
    src/button_text.cpp)
add_library(ViewFerry::button ALIAS view_ferry_button)
target_include_directories(view_ferry_button PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_button PRIVATE ../control/src)
target_compile_features(view_ferry_button PUBLIC cxx_std_11)
target_link_libraries(view_ferry_button PUBLIC ViewFerry::control)

if(WIN32)
    target_sources(view_ferry_button PRIVATE src/win32/button_paint.cpp)
    target_link_libraries(view_ferry_button PRIVATE d2d1 dwrite)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_button PRIVATE
        src/x11_cairo/button_paint.cpp)
    target_link_libraries(view_ferry_button PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_button_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_button_header_test PRIVATE ViewFerry::button)

    add_executable(vf_button_text_test test/text.cpp)
    target_link_libraries(vf_button_text_test PRIVATE ViewFerry::button)
    add_test(NAME button.text COMMAND vf_button_text_test)

    if(WIN32)
        add_executable(vf_button_lifecycle_test test/interaction.cpp)
        target_link_libraries(vf_button_lifecycle_test PRIVATE
            ViewFerry::button ViewFerry::main_windows)
        add_test(NAME button.interaction COMMAND vf_button_lifecycle_test)
        set_tests_properties(button.interaction PROPERTIES TIMEOUT 10)

        add_executable(vf_button_cancel_test test/cancel.cpp)
        target_link_libraries(vf_button_cancel_test PRIVATE
            ViewFerry::button ViewFerry::check_box ViewFerry::main_windows)
        add_test(NAME button.cancel COMMAND vf_button_cancel_test)
        set_tests_properties(button.cancel PROPERTIES TIMEOUT 15)

        add_executable(vf_button_shutdown_callback_test
            test/shutdown_callback.cpp)
        target_link_libraries(vf_button_shutdown_callback_test PRIVATE
            ViewFerry::button ViewFerry::main_windows)
        add_test(NAME button.shutdown_callback
            COMMAND vf_button_shutdown_callback_test)
        set_tests_properties(button.shutdown_callback PROPERTIES TIMEOUT 10)
    endif()
endif()
