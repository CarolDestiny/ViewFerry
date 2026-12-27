# SPDX-License-Identifier: Apache-2.0

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.21)
    project(ViewFerryDisplayCheck LANGUAGES CXX)
    find_package(ViewFerry CONFIG REQUIRED)
    include(CTest)
    set(paint_trace sdk_paint_trace.cpp)
else()
    set(paint_trace native_paint_trace.cpp)
endif()

if(NOT WIN32)
    message(FATAL_ERROR "The display check requires Windows.")
endif()

add_executable(view_ferry_display_check display_check.cpp report.cpp
    report_file.cpp traced_progress.cpp ${paint_trace})
target_compile_features(view_ferry_display_check PRIVATE cxx_std_17)
target_compile_definitions(view_ferry_display_check PRIVATE NOMINMAX WINVER=0x0A00
    _WIN32_WINNT=0x0A00)
set_target_properties(view_ferry_display_check PROPERTIES CXX_EXTENSIONS NO
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
target_link_libraries(view_ferry_display_check PRIVATE ViewFerry::main_windows
    ViewFerry::label ViewFerry::slider ViewFerry::progress_bar user32 comctl32)

if(MINGW)
    target_link_options(view_ferry_display_check PRIVATE -municode -static)
endif()

if(VIEW_FERRY_INSTALL)
    install(TARGETS view_ferry_display_check
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    set(tool_dir "${CMAKE_INSTALL_DATADIR}/ViewFerry/toolchain")
    install(FILES CMakeLists.txt display_check.cpp report.cpp report.hpp
        report_file.cpp report_file.hpp traced_progress.cpp traced_progress.hpp
        sdk_paint_trace.cpp DESTINATION "${tool_dir}/display_check")
    install(FILES test/smoke.cmake DESTINATION "${tool_dir}/display_check/test")
    install(FILES ../isolated_ctest/isolated_ctest.cpp
        DESTINATION "${tool_dir}/isolated_ctest")
    install(FILES README.md
        DESTINATION "${CMAKE_INSTALL_DOCDIR}/display_check")
    install(FILES zh/README.md
        DESTINATION "${CMAKE_INSTALL_DOCDIR}/display_check/zh")
endif()

if(BUILD_TESTING)
    add_executable(vf_display_check_launcher ../isolated_ctest/isolated_ctest.cpp)
    target_compile_features(vf_display_check_launcher PRIVATE cxx_std_11)
    target_link_libraries(vf_display_check_launcher PRIVATE user32)
    if(MINGW)
        target_link_options(vf_display_check_launcher PRIVATE -municode)
    endif()
    add_test(NAME toolchain.display_check COMMAND "${CMAKE_COMMAND}"
        "-Dlauncher=$<TARGET_FILE:vf_display_check_launcher>"
        "-Dapp=$<TARGET_FILE:view_ferry_display_check>"
        "-Doutput=${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/test/smoke.cmake")
    set_tests_properties(toolchain.display_check PROPERTIES TIMEOUT 30)
endif()
