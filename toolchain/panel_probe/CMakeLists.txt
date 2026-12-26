# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.21)
project(ViewFerryPanelProbe LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "The Panel paint probe requires Windows.")
endif()

set(VF_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH
    "ViewFerry source checkout to build and measure")
get_filename_component(view_ferry_source "${VF_SOURCE}" ABSOLUTE
    BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT EXISTS "${view_ferry_source}/CMakeLists.txt" OR
   NOT EXISTS "${view_ferry_source}/source/control/src/control_backend.hpp")
    message(FATAL_ERROR "VF_SOURCE must point to a ViewFerry source checkout.")
endif()

if(MSVC)
    # MSVC's earliest explicit language mode is C++14.
    set(CMAKE_CXX_STANDARD 14)
else()
    set(CMAKE_CXX_STANDARD 11)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(VIEW_FERRY_INSTALL OFF)
add_subdirectory("${view_ferry_source}" view_ferry)

add_executable(view_ferry_panel_probe main.cpp)
target_include_directories(view_ferry_panel_probe PRIVATE
    "${view_ferry_source}/source/control/src")
target_compile_definitions(view_ferry_panel_probe PRIVATE NOMINMAX)
target_link_libraries(view_ferry_panel_probe PRIVATE
    ViewFerry::panel ViewFerry::main_windows comctl32)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME panel_probe.measurement COMMAND view_ferry_panel_probe)
    set_tests_properties(panel_probe.measurement PROPERTIES
        RUN_SERIAL TRUE TIMEOUT 45)
endif()
