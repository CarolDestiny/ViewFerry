# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_binding
    include/view_ferry/binding.hpp
    include/view_ferry/control_binding.hpp
    include/view_ferry/item_binding.hpp
    include/view_ferry/menu_binding.hpp
    include/view_ferry/combo_box_binding.hpp
    include/view_ferry/text_edit_binding.hpp
    src/binding.cpp
    docs/README.md
    docs/zh/README.md)
add_library(ViewFerry::binding ALIAS view_ferry_binding)
target_include_directories(view_ferry_binding PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_binding PUBLIC cxx_std_11)
target_link_libraries(view_ferry_binding PUBLIC ViewFerry::model)

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_binding_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_binding_header_test PRIVATE ViewFerry::binding)
    add_executable(vf_binding_behavior_test test/behavior.cpp)
    target_link_libraries(vf_binding_behavior_test PRIVATE ViewFerry::binding)
    add_test(NAME binding.behavior COMMAND vf_binding_behavior_test)
    add_executable(vf_binding_request_unbind_test test/request_unbind.cpp)
    target_link_libraries(vf_binding_request_unbind_test PRIVATE
        ViewFerry::binding Threads::Threads)
    add_test(NAME binding.request_unbind COMMAND vf_binding_request_unbind_test)
    set_tests_properties(binding.request_unbind PROPERTIES TIMEOUT 30)
    add_executable(vf_binding_items_test test/items.cpp)
    target_link_libraries(vf_binding_items_test PRIVATE
        ViewFerry::binding ViewFerry::menu)
    add_test(NAME binding.items COMMAND vf_binding_items_test)
    add_executable(vf_binding_combo_box_test test/combo_box.cpp)
    target_link_libraries(vf_binding_combo_box_test PRIVATE
        ViewFerry::binding ViewFerry::combo_box)
    add_test(NAME binding.combo_box COMMAND vf_binding_combo_box_test)
    add_executable(vf_binding_text_edit_test test/text_edit.cpp)
    target_link_libraries(vf_binding_text_edit_test PRIVATE
        ViewFerry::binding ViewFerry::text_edit)
    add_test(NAME binding.text_edit COMMAND vf_binding_text_edit_test)
    set_tests_properties(binding.behavior binding.items binding.combo_box binding.text_edit
        PROPERTIES TIMEOUT 15)
    if(WIN32)
        target_link_libraries(vf_binding_request_unbind_test PRIVATE
            ViewFerry::main_windows)
        add_test(NAME binding.request_unbind_window
            COMMAND vf_binding_request_unbind_test --window)
        set_tests_properties(binding.request_unbind_window PROPERTIES TIMEOUT 30)
        add_executable(vf_binding_menu_input_test test/menu_input.cpp)
        target_link_libraries(vf_binding_menu_input_test PRIVATE
            ViewFerry::binding ViewFerry::menu ViewFerry::main_windows)
        add_test(NAME binding.menu_input COMMAND vf_binding_menu_input_test)
        set_tests_properties(binding.menu_input PROPERTIES TIMEOUT 15)
        add_executable(vf_binding_controls_test test/controls.cpp)
        target_link_libraries(vf_binding_controls_test PRIVATE
            ViewFerry::binding ViewFerry::main_windows ViewFerry::label
            ViewFerry::progress_bar ViewFerry::check_box ViewFerry::slider)
        add_test(NAME binding.controls COMMAND vf_binding_controls_test)
    endif()
endif()
