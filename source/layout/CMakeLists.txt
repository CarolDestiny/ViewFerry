# SPDX-License-Identifier: Apache-2.0
add_library(view_ferry_layout
    include/view_ferry/layout.hpp
    src/layout.cpp)
add_library(ViewFerry::layout ALIAS view_ferry_layout)
target_include_directories(view_ferry_layout PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_layout PUBLIC cxx_std_11)
target_link_libraries(view_ferry_layout PUBLIC ViewFerry::error)
if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_layout_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_layout_header_test PRIVATE ViewFerry::layout)
    add_executable(vf_layout_resolve_test test/resolve.cpp)
    target_link_libraries(vf_layout_resolve_test PRIVATE ViewFerry::layout)
    add_test(NAME layout.resolve COMMAND vf_layout_resolve_test)
endif()
