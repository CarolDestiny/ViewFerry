# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.21)
project(ViewFerry VERSION 0.1.0 LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()

option(VIEW_FERRY_INSTALL "Install the ViewFerry CMake package" ${PROJECT_IS_TOP_LEVEL})
if(VIEW_FERRY_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)
endif()

option(VIEW_FERRY_X11 "Build the Linux X11 / Cairo window backend" OFF)
if(VIEW_FERRY_X11)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
        message(FATAL_ERROR "VIEW_FERRY_X11 requires Linux")
    endif()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(ViewFerryCairo REQUIRED IMPORTED_TARGET cairo>=1.10)
    pkg_check_modules(ViewFerryX11 REQUIRED IMPORTED_TARGET
        xcb xcb-keysyms cairo-xcb pangocairo)
endif()

add_subdirectory(source)

if(PROJECT_IS_TOP_LEVEL AND (WIN32 OR VIEW_FERRY_X11))
    option(VIEW_FERRY_BUILD_EXAMPLES "Build and install the native examples" ON)
    if(VIEW_FERRY_BUILD_EXAMPLES)
        add_subdirectory(examples)
    endif()
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND (WIN32 OR VIEW_FERRY_X11))
    find_package(Threads REQUIRED)
    add_executable(view_ferry_download_queue_test
        examples/download_manager/queue_test.cpp
        examples/download_manager/queue.cpp)
    target_link_libraries(view_ferry_download_queue_test PRIVATE
        ViewFerry::error Threads::Threads)
    add_test(NAME examples.download_queue COMMAND view_ferry_download_queue_test)
    set_tests_properties(examples.download_queue PROPERTIES TIMEOUT 30)
endif()

if(PROJECT_IS_TOP_LEVEL AND WIN32)
    add_subdirectory(toolchain)
endif()

if(VIEW_FERRY_INSTALL)
    set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ViewFerry")
    configure_package_config_file(toolchain/ViewFerryConfig.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/ViewFerryConfig.cmake"
        INSTALL_DESTINATION "${package_dir}"
        NO_SET_AND_CHECK_MACRO)
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/ViewFerryConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY ExactVersion)
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/ViewFerryConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/ViewFerryConfigVersion.cmake"
        DESTINATION "${package_dir}")
    install(EXPORT ViewFerryTargets NAMESPACE ViewFerry::
        DESTINATION "${package_dir}")
    install(FILES LICENSE NOTICE
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/ViewFerry")
    install(FILES docs/quick_start.md DESTINATION "${CMAKE_INSTALL_DOCDIR}")
    install(FILES docs/zh/quick_start.md DESTINATION "${CMAKE_INSTALL_DOCDIR}/zh")
endif()
