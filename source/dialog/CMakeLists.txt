# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_dialog
    include/view_ferry/dialog.hpp
    src/dialog.cpp
    docs/README.md
    docs/zh/README.md)
add_library(ViewFerry::dialog ALIAS view_ferry_dialog)
target_include_directories(view_ferry_dialog PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_dialog PUBLIC cxx_std_11)
target_link_libraries(view_ferry_dialog PUBLIC ViewFerry::main_windows)

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_dialog_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_dialog_header_test PRIVATE ViewFerry::dialog)
    add_executable(vf_dialog_lifecycle_test test/lifecycle.cpp)
    target_link_libraries(vf_dialog_lifecycle_test PRIVATE ViewFerry::dialog)
    add_test(NAME dialog.lifecycle COMMAND vf_dialog_lifecycle_test)
endif()
