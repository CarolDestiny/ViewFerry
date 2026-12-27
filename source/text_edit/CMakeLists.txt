# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_text_edit
    include/view_ferry/text_edit.hpp
    docs/README.md
    docs/zh/README.md
    src/text_edit.cpp
    src/text_edit_impl.hpp
    src/text_edit_text.cpp
    src/text_edit_input.cpp
    src/text_edit_composition.cpp
    src/text_edit_mouse.cpp
    src/text_edit_history.cpp
    src/text_edit_clipboard.cpp)
add_library(ViewFerry::text_edit ALIAS view_ferry_text_edit)
target_include_directories(view_ferry_text_edit PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_text_edit PRIVATE ../control/src)
target_compile_features(view_ferry_text_edit PUBLIC cxx_std_11)
target_link_libraries(view_ferry_text_edit PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_text_edit PRIVATE src/win32/text_edit_paint.cpp)
    target_link_libraries(view_ferry_text_edit PRIVATE d2d1 dwrite imm32)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_text_edit PRIVATE
        src/x11_cairo/text_edit_paint.cpp)
    target_link_libraries(view_ferry_text_edit PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_text_edit_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_text_edit_header_test PRIVATE ViewFerry::text_edit)

    add_executable(vf_text_edit_text_test test/text.cpp)
    target_link_libraries(vf_text_edit_text_test PRIVATE ViewFerry::text_edit)
    add_test(NAME text_edit.text COMMAND vf_text_edit_text_test)

    if(WIN32)
        add_executable(vf_text_edit_navigation_test test/navigation.cpp)
        target_include_directories(vf_text_edit_navigation_test PRIVATE ../control/src)
        target_link_libraries(vf_text_edit_navigation_test PRIVATE
            ViewFerry::text_edit ViewFerry::main_windows Threads::Threads)
        add_test(NAME text_edit.navigation COMMAND vf_text_edit_navigation_test)
        set_tests_properties(text_edit.navigation PROPERTIES TIMEOUT 15)

        add_executable(vf_text_edit_actions_test test/actions.cpp)
        target_include_directories(vf_text_edit_actions_test PRIVATE ../control/src)
        target_link_libraries(vf_text_edit_actions_test PRIVATE
            ViewFerry::text_edit ViewFerry::main_windows)
        add_test(NAME text_edit.actions COMMAND vf_text_edit_actions_test)
        set_tests_properties(text_edit.actions PROPERTIES TIMEOUT 15)

        add_executable(vf_text_edit_edited_test test/edited.cpp)
        target_include_directories(vf_text_edit_edited_test PRIVATE ../control/src)
        target_link_libraries(vf_text_edit_edited_test PRIVATE
            ViewFerry::text_edit ViewFerry::main_windows Threads::Threads)
        add_test(NAME text_edit.edited COMMAND vf_text_edit_edited_test)
        set_tests_properties(text_edit.edited PROPERTIES TIMEOUT 15)

        add_executable(vf_text_edit_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_text_edit_lifecycle_test PRIVATE
            ViewFerry::text_edit ViewFerry::main_windows imm32)
        add_test(NAME text_edit.lifecycle COMMAND vf_text_edit_lifecycle_test)
        set_tests_properties(text_edit.lifecycle PROPERTIES TIMEOUT 10)

        add_executable(vf_text_edit_button_connection_test
            test/button_connection.cpp)
        target_link_libraries(vf_text_edit_button_connection_test PRIVATE
            ViewFerry::text_edit ViewFerry::button ViewFerry::main_windows)
        add_test(NAME text_edit.button_connection
            COMMAND vf_text_edit_button_connection_test)
        set_tests_properties(text_edit.button_connection PROPERTIES TIMEOUT 10)
    elseif(VIEW_FERRY_X11)
        add_executable(vf_text_edit_x11_native_test test/x11_native.cpp)
        target_include_directories(vf_text_edit_x11_native_test PRIVATE
            ../main_windows/test)
        target_link_libraries(vf_text_edit_x11_native_test PRIVATE
            ViewFerry::text_edit ViewFerry::main_windows PkgConfig::ViewFerryX11
            Threads::Threads)
        add_test(NAME text_edit.x11_native COMMAND vf_text_edit_x11_native_test)
        set_tests_properties(text_edit.x11_native PROPERTIES TIMEOUT 18)

        find_program(VIEW_FERRY_XVFB_RUN xvfb-run)
        if(VIEW_FERRY_XVFB_RUN)
            foreach(probe IN ITEMS x11_clipboard x11_clipboard_owner)
                set(target "vf_text_edit_${probe}_test")
                add_executable(${target} "test/${probe}.cpp")
                target_include_directories(${target} PRIVATE ../main_windows/test)
                target_link_libraries(${target} PRIVATE
                    ViewFerry::text_edit ViewFerry::main_windows
                    PkgConfig::ViewFerryX11 Threads::Threads)
                add_test(NAME "text_edit.${probe}"
                    COMMAND "${VIEW_FERRY_XVFB_RUN}" -a
                        -s "-screen 0 1280x960x24 -nolisten tcp -noreset"
                        "$<TARGET_FILE:${target}>")
                set_tests_properties("text_edit.${probe}" PROPERTIES TIMEOUT 18)
            endforeach()
        endif()
    endif()
endif()
