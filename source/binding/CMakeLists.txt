# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_binding
    include/view_ferry/binding.hpp
    include/view_ferry/control_binding.hpp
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
    if(WIN32)
        add_executable(vf_binding_controls_test test/controls.cpp)
        target_link_libraries(vf_binding_controls_test PRIVATE
            ViewFerry::binding ViewFerry::main_windows ViewFerry::label
            ViewFerry::progress_bar ViewFerry::check_box ViewFerry::slider)
        add_test(NAME binding.controls COMMAND vf_binding_controls_test)
    endif()
endif()
