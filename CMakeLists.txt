# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.21)
project(ViewFerry LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()

add_subdirectory(source)

if(PROJECT_IS_TOP_LEVEL AND WIN32)
    add_executable(view_ferry_main_windows_demo examples/main_windows_demo.cpp)
    target_link_libraries(view_ferry_main_windows_demo PRIVATE ViewFerry::main_windows)

    add_executable(view_ferry_two_windows_demo examples/two_windows_demo.cpp)
    target_link_libraries(view_ferry_two_windows_demo PRIVATE ViewFerry::main_windows)

    add_executable(view_ferry_button_demo examples/button_demo.cpp)
    target_link_libraries(view_ferry_button_demo PRIVATE
        ViewFerry::button ViewFerry::main_windows)

    add_executable(view_ferry_text_edit_button_demo
        examples/text_edit_button_demo.cpp)
    target_link_libraries(view_ferry_text_edit_button_demo PRIVATE
        ViewFerry::button ViewFerry::main_windows ViewFerry::text_edit)

    add_executable(view_ferry_download_demo examples/download_demo.cpp)
    target_link_libraries(view_ferry_download_demo PRIVATE
        ViewFerry::button ViewFerry::main_windows ViewFerry::progress_bar)

    add_executable(view_ferry_settings_download_demo
        examples/settings_download_demo.cpp)
    target_link_libraries(view_ferry_settings_download_demo PRIVATE
        ViewFerry::binding ViewFerry::button ViewFerry::check_box
        ViewFerry::combo_box ViewFerry::label ViewFerry::main_windows
        ViewFerry::model ViewFerry::panel ViewFerry::progress_bar
        ViewFerry::slider ViewFerry::text_edit)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND WIN32)
    add_subdirectory(toolchain)
endif()
