# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_combo_box
    include/view_ferry/combo_box.hpp
    docs/README.md
    docs/zh/README.md
    src/combo_box.cpp
    src/combo_box_edit.cpp
    src/combo_box_impl.hpp)
add_library(ViewFerry::combo_box ALIAS view_ferry_combo_box)
target_include_directories(view_ferry_combo_box PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_combo_box PRIVATE ../control/src)
target_compile_features(view_ferry_combo_box PUBLIC cxx_std_11)
target_link_libraries(view_ferry_combo_box PUBLIC ViewFerry::control ViewFerry::model)
if(WIN32)
    target_sources(view_ferry_combo_box PRIVATE
        src/win32/combo_box_input.cpp
        src/win32/combo_box_paint.cpp
        src/win32/combo_box_popup.cpp)
    target_link_libraries(view_ferry_combo_box PRIVATE d2d1 dwrite imm32)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_combo_box PRIVATE
        src/x11_cairo/combo_box_input.cpp
        src/x11_cairo/combo_box_paint.cpp)
    target_link_libraries(view_ferry_combo_box PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_combo_box_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_combo_box_header_test PRIVATE ViewFerry::combo_box)
    add_executable(vf_combo_box_value_test test/value.cpp)
    target_link_libraries(vf_combo_box_value_test PRIVATE ViewFerry::combo_box)
    add_test(NAME combo_box.value COMMAND vf_combo_box_value_test)

    add_executable(vf_combo_box_options_test test/options.cpp)
    target_link_libraries(vf_combo_box_options_test PRIVATE ViewFerry::combo_box)
    add_test(NAME combo_box.options COMMAND vf_combo_box_options_test)
    if(WIN32)
        add_executable(vf_combo_box_options_input_test test/options_input.cpp)
        target_link_libraries(vf_combo_box_options_input_test PRIVATE
            ViewFerry::combo_box ViewFerry::main_windows)
        add_test(NAME combo_box.options_input COMMAND vf_combo_box_options_input_test)
        set_tests_properties(combo_box.options_input PROPERTIES TIMEOUT 15 RUN_SERIAL TRUE)

        add_executable(vf_combo_box_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_combo_box_lifecycle_test PRIVATE
            ViewFerry::combo_box ViewFerry::main_windows)
        add_test(NAME combo_box.lifecycle COMMAND vf_combo_box_lifecycle_test)
        set_tests_properties(combo_box.lifecycle PROPERTIES TIMEOUT 10)

        add_executable(vf_combo_box_interaction_test test/interaction.cpp)
        target_link_libraries(vf_combo_box_interaction_test PRIVATE
            ViewFerry::combo_box ViewFerry::main_windows)
        add_test(NAME combo_box.interaction COMMAND vf_combo_box_interaction_test)
        set_tests_properties(combo_box.interaction PROPERTIES TIMEOUT 10 RUN_SERIAL TRUE)
    elseif(VIEW_FERRY_X11)
        find_program(VIEW_FERRY_XVFB_RUN xvfb-run)
        if(VIEW_FERRY_XVFB_RUN)
            add_executable(vf_combo_box_x11_native_test test/x11_native.cpp)
            target_include_directories(vf_combo_box_x11_native_test PRIVATE
                ../main_windows/test)
            target_link_libraries(vf_combo_box_x11_native_test PRIVATE
                ViewFerry::combo_box ViewFerry::main_windows ViewFerry::text_edit
                PkgConfig::ViewFerryX11 Threads::Threads)
            add_test(NAME combo_box.x11_native
                COMMAND "${VIEW_FERRY_XVFB_RUN}" -a
                    -s "-screen 0 1280x960x24 -nolisten tcp -noreset"
                    "$<TARGET_FILE:vf_combo_box_x11_native_test>")
            set_tests_properties(combo_box.x11_native PROPERTIES TIMEOUT 18)
        endif()
    endif()
endif()
