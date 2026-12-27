# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.21)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(ViewFerryExamples LANGUAGES CXX)
    find_package(ViewFerry CONFIG REQUIRED)
    include(CTest)
elseif(NOT DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    # Preserve the executable paths used by the repository presets.
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
endif()

if(NOT WIN32 AND NOT VIEW_FERRY_X11)
    message(FATAL_ERROR "The ViewFerry examples require the Win32 or Linux X11 backend.")
endif()

add_executable(view_ferry_button_demo button_demo.cpp)
target_link_libraries(view_ferry_button_demo PRIVATE
    ViewFerry::button ViewFerry::label ViewFerry::main_windows)

if(BUILD_TESTING)
    add_test(NAME examples.button COMMAND view_ferry_button_demo --smoke)
    set_tests_properties(examples.button PROPERTIES TIMEOUT 30)
endif()

if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR AND VIEW_FERRY_INSTALL)
    install(TARGETS view_ferry_button_demo
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    install(FILES CMakeLists.txt button_demo.cpp
        DESTINATION "${CMAKE_INSTALL_DATADIR}/ViewFerry/examples")
endif()

option(VIEW_FERRY_BUILD_REMOTE_DEMO
    "Build the mutually authenticated OpenSSL remote example" OFF)
if(VIEW_FERRY_BUILD_REMOTE_DEMO)
    add_subdirectory(remote)
endif()
if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR AND VIEW_FERRY_INSTALL)
    install(DIRECTORY remote
        DESTINATION "${CMAKE_INSTALL_DATADIR}/ViewFerry/examples"
        FILES_MATCHING PATTERN "*.cpp" PATTERN "*.hpp" PATTERN "CMakeLists.txt"
        PATTERN "demo_certs.py" PATTERN "check_cli.py" PATTERN "demo.py")
endif()

add_executable(view_ferry_main_windows_demo main_windows_demo.cpp)
target_link_libraries(view_ferry_main_windows_demo PRIVATE ViewFerry::main_windows)

add_executable(view_ferry_two_windows_demo two_windows_demo.cpp)
target_link_libraries(view_ferry_two_windows_demo PRIVATE ViewFerry::main_windows)

add_executable(view_ferry_text_edit_button_demo
    text_edit_button_demo.cpp)
target_link_libraries(view_ferry_text_edit_button_demo PRIVATE
    ViewFerry::button ViewFerry::label ViewFerry::main_windows ViewFerry::text_edit)

add_executable(view_ferry_download_demo download_demo.cpp)
target_link_libraries(view_ferry_download_demo PRIVATE
    ViewFerry::button ViewFerry::main_windows ViewFerry::progress_bar)

add_executable(view_ferry_settings_download_demo
    settings_download_demo.cpp
    download_manager/queue.cpp
    download_manager/add_dialog.cpp
    download_manager/manager.cpp
    download_manager/smoke.cpp)
target_link_libraries(view_ferry_settings_download_demo PRIVATE
    ViewFerry::binding ViewFerry::button ViewFerry::check_box
    ViewFerry::combo_box ViewFerry::dialog ViewFerry::image ViewFerry::label
    ViewFerry::list_view ViewFerry::main_windows ViewFerry::menu
    ViewFerry::model ViewFerry::panel ViewFerry::progress_bar
    ViewFerry::radio_button ViewFerry::scroll_view ViewFerry::separator
    ViewFerry::slider ViewFerry::status_bar ViewFerry::tab_view
    ViewFerry::text_edit ViewFerry::toggle_switch ViewFerry::toolbar)

add_executable(view_ferry_control_gallery_demo
    control_gallery_demo.cpp gallery_chart.hpp gallery_inputs.hpp gallery_list.hpp gallery_task.hpp)
target_link_libraries(view_ferry_control_gallery_demo PRIVATE
    ViewFerry::binding ViewFerry::button ViewFerry::check_box ViewFerry::combo_box
    ViewFerry::image ViewFerry::label ViewFerry::list_view
    ViewFerry::main_windows ViewFerry::menu ViewFerry::panel
    ViewFerry::progress_bar ViewFerry::radio_button ViewFerry::scroll_view
    ViewFerry::separator ViewFerry::slider ViewFerry::status_bar
    ViewFerry::tab_view ViewFerry::text_edit ViewFerry::toggle_switch
    ViewFerry::toolbar ViewFerry::model)

if(WIN32)
    target_link_libraries(view_ferry_text_edit_button_demo PRIVATE user32)
    target_link_libraries(view_ferry_settings_download_demo PRIVATE user32)
elseif(VIEW_FERRY_X11)
    # Native smoke input uses a separate XCB connection. The installed
    # examples carry the same self-contained test helper as the source build.
    if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
        configure_file(../source/main_windows/test/x11_test_window.hpp
            x11_test_window.hpp COPYONLY)
    endif()
    foreach(sample IN ITEMS view_ferry_control_gallery_demo
                            view_ferry_text_edit_button_demo
                            view_ferry_settings_download_demo)
        target_include_directories(${sample} PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
        target_link_libraries(${sample} PRIVATE PkgConfig::ViewFerryX11)
    endforeach()
endif()

if(WIN32)
    add_executable(view_ferry_read_only_viewer read_only/viewer.cpp)
    target_link_libraries(view_ferry_read_only_viewer PRIVATE
        ViewFerry::observation_view ViewFerry::observation)

    add_executable(view_ferry_read_only_demo
        read_only/host.cpp read_only/process_win32.cpp read_only/smoke.cpp)
    target_link_libraries(view_ferry_read_only_demo PRIVATE
        ViewFerry::main_windows ViewFerry::observation ViewFerry::label
        ViewFerry::button ViewFerry::check_box ViewFerry::progress_bar user32)
    add_dependencies(view_ferry_read_only_demo view_ferry_read_only_viewer)

    add_executable(view_ferry_interaction_demo
        interaction/host.cpp interaction/client.cpp interaction/observer.cpp
        interaction/process_win32.cpp)
    target_link_libraries(view_ferry_interaction_demo PRIVATE
        ViewFerry::main_windows ViewFerry::observation ViewFerry::observation_view
        ViewFerry::label ViewFerry::button user32)
endif()

if(BUILD_TESTING)
    if(WIN32 AND NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
        add_executable(vf_gallery_inputs_test test/gallery_inputs.cpp)
        target_link_libraries(vf_gallery_inputs_test PRIVATE
            ViewFerry::binding ViewFerry::main_windows ViewFerry::label ViewFerry::text_edit
            ViewFerry::combo_box ViewFerry::check_box ViewFerry::slider
            ViewFerry::radio_button ViewFerry::toggle_switch
            ViewFerry::scroll_view ViewFerry::tab_view user32)
        add_test(NAME examples.gallery_inputs COMMAND vf_gallery_inputs_test)
        add_executable(vf_gallery_task_test test/gallery_task.cpp)
        target_link_libraries(vf_gallery_task_test PRIVATE
            ViewFerry::binding ViewFerry::main_windows ViewFerry::label
            ViewFerry::text_edit ViewFerry::combo_box ViewFerry::check_box
            ViewFerry::radio_button ViewFerry::toggle_switch ViewFerry::scroll_view
            ViewFerry::tab_view ViewFerry::button ViewFerry::slider
            ViewFerry::status_bar ViewFerry::progress_bar user32)
        add_test(NAME examples.gallery_task COMMAND vf_gallery_task_test)
        add_executable(vf_gallery_list_test test/gallery_list.cpp)
        target_link_libraries(vf_gallery_list_test PRIVATE
            ViewFerry::binding ViewFerry::button ViewFerry::label ViewFerry::list_view
            ViewFerry::main_windows ViewFerry::menu ViewFerry::model
            ViewFerry::text_edit user32)
        add_test(NAME examples.gallery_list COMMAND vf_gallery_list_test)
        set_tests_properties(examples.gallery_inputs examples.gallery_task
            examples.gallery_list PROPERTIES TIMEOUT 20)
    endif()
    add_test(NAME examples.read_field COMMAND view_ferry_text_edit_button_demo --smoke)
    set_tests_properties(examples.read_field PROPERTIES TIMEOUT 20)
    if(WIN32)
        add_test(NAME examples.interaction
            COMMAND view_ferry_interaction_demo --smoke)
        set_tests_properties(examples.interaction PROPERTIES TIMEOUT 30)
        add_test(NAME examples.read_only COMMAND view_ferry_read_only_demo --smoke)
        set_tests_properties(examples.read_only PROPERTIES TIMEOUT 30)
    endif()

    add_test(NAME examples.settings_download
        COMMAND view_ferry_settings_download_demo --smoke)
    add_test(NAME examples.settings_download_keyboard
        COMMAND view_ferry_settings_download_demo --smoke-keyboard)
    add_test(NAME examples.settings_download_popup_close
        COMMAND view_ferry_settings_download_demo --smoke-popup-close)
    if(VIEW_FERRY_X11)
        find_program(VIEW_FERRY_XVFB_RUN xvfb-run)
        if(VIEW_FERRY_XVFB_RUN)
            add_test(NAME examples.gallery_x11
                COMMAND "${VIEW_FERRY_XVFB_RUN}" -a
                    -s "-screen 0 1280x960x24 -nolisten tcp -noreset"
                    "$<TARGET_FILE:view_ferry_control_gallery_demo>" --smoke-x11)
            set_tests_properties(examples.gallery_x11 PROPERTIES TIMEOUT 25)
        endif()
    endif()
    add_test(NAME examples.responsive_gallery
        COMMAND view_ferry_control_gallery_demo --smoke)
    set_tests_properties(examples.settings_download
        examples.settings_download_keyboard
        examples.settings_download_popup_close
        examples.responsive_gallery
        PROPERTIES TIMEOUT 30)
endif()

if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR AND VIEW_FERRY_INSTALL)
    install(TARGETS
        view_ferry_main_windows_demo view_ferry_two_windows_demo
        view_ferry_text_edit_button_demo
        view_ferry_download_demo view_ferry_settings_download_demo
        view_ferry_control_gallery_demo
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    install(FILES main_windows_demo.cpp two_windows_demo.cpp
        text_edit_button_demo.cpp download_demo.cpp
        settings_download_demo.cpp control_gallery_demo.cpp gallery_chart.hpp
        gallery_inputs.hpp gallery_list.hpp gallery_task.hpp responsive.hpp
        DESTINATION "${CMAKE_INSTALL_DATADIR}/ViewFerry/examples")
    if(WIN32)
        install(TARGETS view_ferry_read_only_demo view_ferry_read_only_viewer
            view_ferry_interaction_demo RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
        install(DIRECTORY read_only interaction
            DESTINATION "${CMAKE_INSTALL_DATADIR}/ViewFerry/examples"
            FILES_MATCHING PATTERN "*.cpp" PATTERN "*.hpp")
    elseif(VIEW_FERRY_X11)
        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/x11_test_window.hpp" gallery_x11_smoke.hpp
            DESTINATION "${CMAKE_INSTALL_DATADIR}/ViewFerry/examples")
    endif()
    install(DIRECTORY download_manager
        DESTINATION "${CMAKE_INSTALL_DATADIR}/ViewFerry/examples"
        FILES_MATCHING PATTERN "*.cpp" PATTERN "*.hpp" PATTERN "*_test.cpp" EXCLUDE)
endif()
