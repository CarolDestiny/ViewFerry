# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.21)
project(ViewFerryHistoryProbe LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "This probe measures Windows process memory.")
endif()

find_package(ViewFerry CONFIG REQUIRED)
include(CTest)

option(VIEW_FERRY_HISTORY_PAGE_PROBE
    "Measure full history reads against the ObservationPage API" OFF)

add_executable(view_ferry_history_probe main.cpp)
target_link_libraries(view_ferry_history_probe PRIVATE
    ViewFerry::main_windows ViewFerry::progress_bar psapi)
target_compile_definitions(view_ferry_history_probe PRIVATE NOMINMAX)
if(MSVC)
    # MSVC's earliest explicit language mode is C++14.
    set_target_properties(view_ferry_history_probe PROPERTIES CXX_STANDARD 14)
else()
    set_target_properties(view_ferry_history_probe PROPERTIES CXX_STANDARD 11)
endif()
set_target_properties(view_ferry_history_probe PROPERTIES
    CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
if(VIEW_FERRY_HISTORY_PAGE_PROBE)
    target_compile_definitions(view_ferry_history_probe PRIVATE
        VIEW_FERRY_HISTORY_PAGE_PROBE)
endif()
if(BUILD_TESTING)
    set(modes unread polling)
    if(VIEW_FERRY_HISTORY_PAGE_PROBE)
        list(APPEND modes full paged)
    endif()
    foreach(mode IN LISTS modes)
        add_test(NAME history.${mode} COMMAND view_ferry_history_probe ${mode})
        set_tests_properties(history.${mode} PROPERTIES RUN_SERIAL TRUE TIMEOUT 180)
    endforeach()
endif()
