# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_remote
    include/view_ferry/remote_channel.hpp
    include/view_ferry/remote_view.hpp
    src/remote_view.cpp
    docs/README.md
    docs/zh/README.md)
add_library(ViewFerry::remote ALIAS view_ferry_remote)
target_include_directories(view_ferry_remote PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_remote PUBLIC cxx_std_11)
target_link_libraries(view_ferry_remote PUBLIC ViewFerry::observation)

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_remote_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_remote_header_test PRIVATE ViewFerry::remote)
    add_executable(vf_remote_view_test test/remote_view.cpp)
    target_link_libraries(vf_remote_view_test PRIVATE ViewFerry::remote)
    add_test(NAME remote.view COMMAND vf_remote_view_test)
    set_tests_properties(remote.view PROPERTIES TIMEOUT 15)
endif()
