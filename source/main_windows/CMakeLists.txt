# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_main_windows INTERFACE include/view_ferry/main_windows.hpp)
add_library(ViewFerry::main_windows ALIAS view_ferry_main_windows)
target_include_directories(view_ferry_main_windows INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_main_windows INTERFACE cxx_std_11)
target_link_libraries(view_ferry_main_windows INTERFACE ViewFerry::error)

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_main_windows_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_main_windows_header_test PRIVATE ViewFerry::main_windows)
endif()
