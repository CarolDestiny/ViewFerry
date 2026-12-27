# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_main_windows include/view_ferry/main_windows.hpp)
if(WIN32 OR VIEW_FERRY_X11)
    target_sources(view_ferry_main_windows PRIVATE
        src/main_windows_impl.hpp
        src/main_windows_commands.cpp
        src/main_windows_controls.cpp
        src/main_windows_state.cpp
        src/main_windows_interaction.cpp
        src/main_windows_observation.cpp)
    target_include_directories(view_ferry_main_windows PRIVATE src)
endif()
if(WIN32)
    target_sources(view_ferry_main_windows PRIVATE
        include/view_ferry/d2d1_window_resources.hpp
        src/win32_d2d1/d2d1_window_resources.cpp
        src/win32_d2d1/win32_message_ids.hpp
        src/win32_d2d1/main_windows_messages.cpp
        src/win32_d2d1/main_windows_controls.cpp
        src/win32_d2d1/main_windows_lifetime.cpp
        src/win32_d2d1/main_windows_visibility.cpp
        src/win32_d2d1/main_windows_title.cpp
        src/win32_d2d1/main_windows_geometry.cpp
        src/win32_d2d1/main_windows_close.cpp
        src/win32_d2d1/main_windows_thread.cpp)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_main_windows PRIVATE
        src/x11_cairo/main_windows_thread.cpp
        src/x11_cairo/main_windows_window.cpp
        src/x11_cairo/main_windows_events.cpp
        src/x11_cairo/main_windows_clipboard.cpp
        src/x11_cairo/main_windows_popup.cpp
        src/x11_cairo/x11_requests.hpp)
    target_link_libraries(view_ferry_main_windows PRIVATE
        PkgConfig::ViewFerryX11 Threads::Threads)
else()
    target_sources(view_ferry_main_windows PRIVATE src/unsupported.cpp)
endif()
add_library(ViewFerry::main_windows ALIAS view_ferry_main_windows)
target_include_directories(view_ferry_main_windows PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_main_windows PUBLIC cxx_std_11)
target_link_libraries(view_ferry_main_windows PUBLIC
    ViewFerry::error ViewFerry::control ViewFerry::layout ViewFerry::observation)
target_include_directories(view_ferry_main_windows PRIVATE ../control/src)
if(WIN32)
    target_link_libraries(view_ferry_main_windows PUBLIC user32)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_main_windows_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_main_windows_header_test PRIVATE ViewFerry::main_windows)

    if(WIN32 OR VIEW_FERRY_X11)
        add_executable(vf_main_windows_observation_allocation_test
            test/observation_allocation.cpp)
        target_link_libraries(vf_main_windows_observation_allocation_test PRIVATE
            ViewFerry::main_windows Threads::Threads)
        add_test(NAME main_windows.observation_allocation
            COMMAND vf_main_windows_observation_allocation_test)
        set_tests_properties(main_windows.observation_allocation PROPERTIES TIMEOUT 15)

        add_executable(vf_main_windows_observation_page_test
            test/observation_page.cpp)
        target_link_libraries(vf_main_windows_observation_page_test PRIVATE
            ViewFerry::main_windows Threads::Threads)
        add_test(NAME main_windows.observation_page
            COMMAND vf_main_windows_observation_page_test)
        set_tests_properties(main_windows.observation_page PROPERTIES TIMEOUT 15)
        add_executable(vf_main_windows_observation_prepare_page_test
            test/observation_prepare_page.cpp)
        target_link_libraries(vf_main_windows_observation_prepare_page_test
            PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.observation_prepare_page
            COMMAND vf_main_windows_observation_prepare_page_test)
        set_tests_properties(main_windows.observation_prepare_page
            PROPERTIES TIMEOUT 20)
    endif()

    if(WIN32)
        add_executable(vf_responsive_test test/responsive.cpp)
        target_link_libraries(vf_responsive_test PRIVATE ViewFerry::main_windows
            ViewFerry::button ViewFerry::label ViewFerry::scroll_view ViewFerry::panel)
        add_test(NAME main_windows.responsive COMMAND vf_responsive_test)
        set_tests_properties(main_windows.responsive PROPERTIES TIMEOUT 30)
        add_executable(vf_main_windows_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_main_windows_lifecycle_test PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.lifecycle COMMAND vf_main_windows_lifecycle_test)
        add_executable(vf_main_windows_two_windows_test test/two_windows.cpp)
        target_link_libraries(vf_main_windows_two_windows_test PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.two_windows COMMAND vf_main_windows_two_windows_test)
        add_executable(vf_main_windows_repeated_lifecycle_test
            test/repeated_lifecycle.cpp)
        target_link_libraries(vf_main_windows_repeated_lifecycle_test
            PRIVATE ViewFerry::main_windows psapi)
        add_test(NAME main_windows.repeated_lifecycle
            COMMAND vf_main_windows_repeated_lifecycle_test)
        add_test(NAME main_windows.repeated_inactive
            COMMAND vf_main_windows_repeated_lifecycle_test --inactive)
        set_tests_properties(main_windows.repeated_inactive PROPERTIES TIMEOUT 10)
        add_executable(vf_main_windows_user_close_test test/user_close.cpp)
        target_link_libraries(vf_main_windows_user_close_test PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.user_close COMMAND vf_main_windows_user_close_test)
        add_executable(vf_main_windows_show_first_frame_test
            test/show_first_frame.cpp)
        target_link_libraries(vf_main_windows_show_first_frame_test PRIVATE
            ViewFerry::main_windows Threads::Threads)
        add_test(NAME main_windows.show_first_frame
            COMMAND vf_main_windows_show_first_frame_test)
        add_test(NAME main_windows.inactive_first_frame
            COMMAND vf_main_windows_show_first_frame_test --inactive)
        set_tests_properties(main_windows.show_first_frame main_windows.inactive_first_frame
            PROPERTIES TIMEOUT 15)
        add_executable(vf_main_windows_show_inactive_test test/show_inactive.cpp)
        target_link_libraries(vf_main_windows_show_inactive_test PRIVATE
            ViewFerry::main_windows Threads::Threads)
        add_test(NAME main_windows.show_inactive
            COMMAND vf_main_windows_show_inactive_test)
        set_tests_properties(main_windows.show_inactive PROPERTIES TIMEOUT 15)
        add_executable(vf_main_windows_modal_loop_test test/modal_loop.cpp)
        target_link_libraries(vf_main_windows_modal_loop_test PRIVATE
            ViewFerry::main_windows ViewFerry::combo_box)
        foreach(mode IN ITEMS menu move size raii)
            add_test(NAME main_windows.modal_${mode}
                COMMAND vf_main_windows_modal_loop_test ${mode})
            set_tests_properties(main_windows.modal_${mode} PROPERTIES TIMEOUT 12)
        endforeach()
        add_executable(vf_main_windows_resize_exit_test test/resize_exit.cpp)
        target_link_libraries(vf_main_windows_resize_exit_test PRIVATE
            ViewFerry::main_windows ViewFerry::progress_bar)
        add_test(NAME main_windows.resize_exit
            COMMAND vf_main_windows_resize_exit_test)
        set_tests_properties(main_windows.resize_exit PROPERTIES TIMEOUT 15)
        add_executable(vf_main_windows_close_order_test test/close_order.cpp)
        target_link_libraries(vf_main_windows_close_order_test PRIVATE
            ViewFerry::main_windows Threads::Threads)
        add_test(NAME main_windows.close_order COMMAND vf_main_windows_close_order_test)
        set_tests_properties(main_windows.close_order PROPERTIES TIMEOUT 10)
        add_executable(vf_main_windows_creation_failure_test test/creation_failure.cpp)
        target_link_libraries(vf_main_windows_creation_failure_test PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.creation_failure COMMAND vf_main_windows_creation_failure_test)
        add_executable(vf_main_windows_placement_test test/placement.cpp)
        target_link_libraries(vf_main_windows_placement_test PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.placement COMMAND vf_main_windows_placement_test)
        add_executable(vf_control_lifecycle_test test/controls.cpp)
        target_link_libraries(vf_control_lifecycle_test PRIVATE ViewFerry::main_windows)
        add_test(NAME control.lifecycle COMMAND vf_control_lifecycle_test)
        set_tests_properties(control.lifecycle PROPERTIES
            LABELS "native_presenter;win32_d2d1")
        add_executable(vf_main_windows_observation_attachment_test
            test/observation_attachment.cpp)
        target_link_libraries(vf_main_windows_observation_attachment_test
            PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.observation_attachment
            COMMAND vf_main_windows_observation_attachment_test)
        add_executable(vf_main_windows_observation_control_values_test
            test/observation_control_values.cpp)
        target_link_libraries(vf_main_windows_observation_control_values_test
            PRIVATE ViewFerry::main_windows ViewFerry::button
            ViewFerry::text_edit)
        add_test(NAME main_windows.observation_control_values
            COMMAND vf_main_windows_observation_control_values_test)
        add_executable(vf_main_windows_observation_prepare_test
            test/observation_prepare.cpp)
        target_link_libraries(vf_main_windows_observation_prepare_test
            PRIVATE ViewFerry::main_windows ViewFerry::button)
        add_test(NAME main_windows.observation_prepare
            COMMAND vf_main_windows_observation_prepare_test)
        add_executable(vf_main_windows_observation_actions_test
            test/observation_actions.cpp)
        target_link_libraries(vf_main_windows_observation_actions_test
            PRIVATE ViewFerry::main_windows ViewFerry::button)
        add_test(NAME main_windows.observation_actions
            COMMAND vf_main_windows_observation_actions_test)
        add_executable(vf_main_windows_observation_replacement_test
            test/observation_replacement.cpp)
        target_link_libraries(vf_main_windows_observation_replacement_test
            PRIVATE ViewFerry::main_windows ViewFerry::button)
        add_test(NAME main_windows.observation_replacement
            COMMAND vf_main_windows_observation_replacement_test)
        add_executable(vf_main_windows_interaction_test test/interaction.cpp)
        target_link_libraries(vf_main_windows_interaction_test PRIVATE
            ViewFerry::main_windows ViewFerry::button ViewFerry::label
            ViewFerry::panel Threads::Threads)
        add_test(NAME main_windows.interaction
            COMMAND vf_main_windows_interaction_test)
        set_tests_properties(main_windows.interaction PROPERTIES TIMEOUT 20)
        add_executable(vf_main_windows_nested_controls_test
            test/nested_controls.cpp)
        target_link_libraries(vf_main_windows_nested_controls_test
            PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.nested_controls
            COMMAND vf_main_windows_nested_controls_test)
        add_executable(vf_main_windows_focus_test test/focus.cpp)
        target_link_libraries(vf_main_windows_focus_test PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.focus COMMAND vf_main_windows_focus_test)
        add_executable(vf_main_windows_nested_close_test test/nested_close.cpp)
        target_link_libraries(vf_main_windows_nested_close_test PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.nested_close COMMAND vf_main_windows_nested_close_test)
        set_tests_properties(main_windows.lifecycle main_windows.two_windows
            main_windows.repeated_lifecycle main_windows.user_close
            main_windows.creation_failure main_windows.placement control.lifecycle
            main_windows.observation_attachment
            main_windows.observation_control_values
            main_windows.observation_prepare
            main_windows.observation_actions
            main_windows.observation_replacement
            main_windows.nested_controls main_windows.focus
            main_windows.nested_close
            PROPERTIES TIMEOUT 10)
    elseif(VIEW_FERRY_X11)
        foreach(probe IN ITEMS lifecycle nested_controls observation_attachment
                observation_prepare interaction x11_lifecycle x11_native x11_display
                x11_popup_lifetime x11_input_routing)
            add_executable(vf_main_windows_${probe}_test test/${probe}.cpp)
            target_link_libraries(vf_main_windows_${probe}_test PRIVATE
                ViewFerry::main_windows ViewFerry::button ViewFerry::label
                PkgConfig::ViewFerryX11 Threads::Threads)
            add_test(NAME main_windows.${probe} COMMAND vf_main_windows_${probe}_test)
            set_tests_properties(main_windows.${probe} PROPERTIES TIMEOUT 20)
        endforeach()
        # This probe acts as a window manager. Always give it its own display.
        find_program(VIEW_FERRY_XVFB_RUN xvfb-run)
        if(VIEW_FERRY_XVFB_RUN)
            add_executable(vf_main_windows_x11_inactive_test test/x11_inactive.cpp)
            target_link_libraries(vf_main_windows_x11_inactive_test PRIVATE
                ViewFerry::main_windows PkgConfig::ViewFerryX11 Threads::Threads)
            add_test(NAME main_windows.x11_inactive COMMAND
                "${VIEW_FERRY_XVFB_RUN}" -a $<TARGET_FILE:vf_main_windows_x11_inactive_test>)
            set_tests_properties(main_windows.x11_inactive PROPERTIES TIMEOUT 20)
        endif()
        target_include_directories(vf_main_windows_x11_lifecycle_test PRIVATE
            ../control/src)
        target_link_libraries(vf_main_windows_x11_popup_lifetime_test PRIVATE
            ViewFerry::menu)
        target_link_libraries(vf_main_windows_x11_input_routing_test PRIVATE
            ViewFerry::menu ViewFerry::panel)
        target_link_libraries(vf_main_windows_x11_display_test PRIVATE
            ViewFerry::image ViewFerry::separator ViewFerry::status_bar)
        target_link_libraries(vf_main_windows_x11_native_test PRIVATE
            ViewFerry::check_box ViewFerry::progress_bar)
    else()
        add_executable(vf_main_windows_unsupported_test test/unsupported.cpp)
        target_link_libraries(vf_main_windows_unsupported_test
            PRIVATE ViewFerry::main_windows)
        add_test(NAME main_windows.unsupported
            COMMAND vf_main_windows_unsupported_test)
    endif()
endif()
