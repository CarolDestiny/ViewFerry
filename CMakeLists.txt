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
        examples/settings_download_demo.cpp
        examples/download_manager/queue.cpp
        examples/download_manager/add_dialog.cpp
        examples/download_manager/manager.cpp
        examples/download_manager/smoke.cpp)
    target_link_libraries(view_ferry_settings_download_demo PRIVATE
        ViewFerry::binding ViewFerry::button ViewFerry::check_box
        ViewFerry::combo_box ViewFerry::dialog ViewFerry::image ViewFerry::label
        ViewFerry::list_view ViewFerry::main_windows ViewFerry::menu
        ViewFerry::model ViewFerry::panel ViewFerry::progress_bar
        ViewFerry::radio_button ViewFerry::scroll_view ViewFerry::separator
        ViewFerry::slider ViewFerry::status_bar ViewFerry::tab_view
        ViewFerry::text_edit ViewFerry::toggle_switch ViewFerry::toolbar)

    add_executable(view_ferry_control_gallery_demo
        examples/control_gallery_demo.cpp)
    target_link_libraries(view_ferry_control_gallery_demo PRIVATE
        ViewFerry::button ViewFerry::check_box ViewFerry::combo_box
        ViewFerry::image ViewFerry::label ViewFerry::list_view
        ViewFerry::main_windows ViewFerry::menu ViewFerry::panel
        ViewFerry::progress_bar ViewFerry::radio_button ViewFerry::scroll_view
        ViewFerry::separator ViewFerry::slider ViewFerry::status_bar
        ViewFerry::tab_view ViewFerry::text_edit ViewFerry::toggle_switch
        ViewFerry::toolbar ViewFerry::model)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND WIN32)
    add_executable(view_ferry_download_queue_test
        examples/download_manager/queue_test.cpp
        examples/download_manager/queue.cpp)
    target_link_libraries(view_ferry_download_queue_test PRIVATE ViewFerry::error)
    add_test(NAME examples.download_queue COMMAND view_ferry_download_queue_test)
    add_test(NAME examples.settings_download
        COMMAND view_ferry_settings_download_demo --smoke)
    add_test(NAME examples.responsive_gallery
        COMMAND view_ferry_control_gallery_demo --smoke)
    set_tests_properties(examples.download_queue examples.settings_download
        examples.responsive_gallery
        PROPERTIES TIMEOUT 30)
    add_subdirectory(toolchain)
endif()
