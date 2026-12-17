# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_error INTERFACE include/view_ferry/error.hpp)
add_library(ViewFerry::error ALIAS view_ferry_error)
target_include_directories(view_ferry_error INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_error INTERFACE cxx_std_11)

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_error_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_error_header_test PRIVATE ViewFerry::error)
endif()
