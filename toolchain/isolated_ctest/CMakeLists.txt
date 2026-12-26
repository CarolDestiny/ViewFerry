# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.21)
project(ViewFerryIsolatedCTest LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "The isolated desktop launcher requires Windows.")
endif()

add_executable(isolated_ctest isolated_ctest.cpp)
target_compile_features(isolated_ctest PRIVATE cxx_std_11)
set_target_properties(isolated_ctest PROPERTIES CXX_EXTENSIONS NO)
target_link_libraries(isolated_ctest PRIVATE user32)
if(MINGW)
    target_link_options(isolated_ctest PRIVATE -municode)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(isolated_desktop_probe test/desktop_probe.cpp)
    target_compile_features(isolated_desktop_probe PRIVATE cxx_std_11)
    set_target_properties(isolated_desktop_probe PROPERTIES CXX_EXTENSIONS NO)
    target_link_libraries(isolated_desktop_probe PRIVATE user32)

    set(smoke_dir "${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>")
    file(GENERATE OUTPUT "${smoke_dir}/CTestTestfile.cmake"
        CONTENT "add_test(desktop_probe [==[$<TARGET_FILE:isolated_desktop_probe>]==])\nset_tests_properties(desktop_probe PROPERTIES TIMEOUT 10)\n")
    add_test(NAME isolated_ctest.smoke COMMAND "${CMAKE_COMMAND}"
        "-Dlauncher=$<TARGET_FILE:isolated_ctest>"
        "-Dctest=${CMAKE_CTEST_COMMAND}"
        "-Dsmoke_dir=${smoke_dir}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/test/smoke.cmake")
    set_tests_properties(isolated_ctest.smoke PROPERTIES TIMEOUT 30)
endif()
