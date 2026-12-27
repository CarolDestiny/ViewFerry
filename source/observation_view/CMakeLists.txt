# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_observation_view
    include/view_ferry/observation_view.hpp
    include/view_ferry/observation_painter.hpp
    src/replica_values.cpp
    src/replica_values.hpp
    src/painted_replica.cpp
    src/painted_replica.hpp
    docs/README.md
    docs/zh/README.md
    src/observation_view.cpp)
add_library(ViewFerry::observation_view ALIAS view_ferry_observation_view)
target_include_directories(view_ferry_observation_view PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_observation_view PUBLIC cxx_std_11)
target_link_libraries(view_ferry_observation_view
    PUBLIC ViewFerry::observation ViewFerry::control
    PRIVATE ViewFerry::main_windows ViewFerry::label ViewFerry::progress_bar
        ViewFerry::button ViewFerry::check_box ViewFerry::combo_box
        ViewFerry::text_edit ViewFerry::radio_button ViewFerry::toggle_switch
        ViewFerry::slider ViewFerry::separator ViewFerry::status_bar
        ViewFerry::panel ViewFerry::toolbar)

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_observation_view_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_observation_view_header_test PRIVATE
        ViewFerry::observation_view)
    if(WIN32 OR VIEW_FERRY_X11)
        add_executable(vf_observation_view_forms_test test/forms.cpp)
        target_link_libraries(vf_observation_view_forms_test PRIVATE
            ViewFerry::observation_view ViewFerry::main_windows
            ViewFerry::check_box ViewFerry::button ViewFerry::text_edit
            ViewFerry::combo_box ViewFerry::radio_button ViewFerry::toggle_switch
            ViewFerry::slider ViewFerry::separator ViewFerry::status_bar
            ViewFerry::panel ViewFerry::toolbar)
        add_test(NAME observation_view.forms COMMAND vf_observation_view_forms_test)
        set_tests_properties(observation_view.forms PROPERTIES TIMEOUT 20)
        add_executable(vf_observation_view_painter_test test/painter.cpp)
        target_link_libraries(vf_observation_view_painter_test PRIVATE
            ViewFerry::observation_view)
        add_test(NAME observation_view.painter COMMAND vf_observation_view_painter_test)
        set_tests_properties(observation_view.painter PROPERTIES TIMEOUT 15)
        add_executable(vf_observation_view_click_test test/click.cpp)
        target_link_libraries(vf_observation_view_click_test PRIVATE
            ViewFerry::observation_view)
        add_test(NAME observation_view.click COMMAND vf_observation_view_click_test)
        set_tests_properties(observation_view.click PROPERTIES TIMEOUT 15)
    endif()
    add_executable(vf_observation_view_reconstruction_test test/reconstruction.cpp)
    target_link_libraries(vf_observation_view_reconstruction_test PRIVATE
        ViewFerry::observation_view)
    add_test(NAME observation_view.reconstruction
        COMMAND vf_observation_view_reconstruction_test)
    set_tests_properties(observation_view.reconstruction PROPERTIES TIMEOUT 15)
endif()
