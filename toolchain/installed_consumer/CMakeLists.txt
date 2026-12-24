# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.21)
project(ViewFerryInstalledConsumer LANGUAGES CXX)

find_package(ViewFerry CONFIG REQUIRED)
include(CTest)

option(VIEW_FERRY_CONSUMER_CHECK_HEADERS
    "Compile each installed ViewFerry header in its own translation unit" OFF)

set(header_probes)
if(VIEW_FERRY_CONSUMER_CHECK_HEADERS)
    get_target_property(include_dirs ViewFerry::button INTERFACE_INCLUDE_DIRECTORIES)
    set(headers)
    foreach(include_dir IN LISTS include_dirs)
        file(GLOB_RECURSE installed_headers CONFIGURE_DEPENDS
            RELATIVE "${include_dir}" "${include_dir}/view_ferry/*.hpp")
        list(APPEND headers ${installed_headers})
    endforeach()
    list(REMOVE_DUPLICATES headers)
    if(NOT headers)
        message(FATAL_ERROR "No public headers found in the ViewFerry package")
    endif()
    foreach(header IN LISTS headers)
        set(probe "${CMAKE_CURRENT_BINARY_DIR}/headers/${header}.cpp")
        file(CONFIGURE OUTPUT "${probe}" CONTENT "#include <${header}>\n")
        list(APPEND header_probes "${probe}")
    endforeach()
endif()

if(MSVC)
    # Microsoft's compiler offers C++14 as its earliest language mode.
    set(oldest 14)
else()
    set(oldest 11)
endif()

foreach(level IN ITEMS ${oldest} 17)
    set(client view_ferry_consumer_${level})
    add_executable(${client} main.cpp ${header_probes})
    target_link_libraries(${client} PRIVATE ViewFerry::main_windows ViewFerry::button)
    set_target_properties(${client} PROPERTIES
        CXX_STANDARD ${level} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO
        NO_SYSTEM_FROM_IMPORTED YES)
    target_compile_definitions(${client} PRIVATE VF_CONSUMER_CXX_LEVEL=${level})
    if(NOT MSVC AND CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
        target_compile_options(${client} PRIVATE -pedantic-errors)
    endif()

    if(VIEW_FERRY_X11)
        target_compile_definitions(${client} PRIVATE VF_CONSUMER_HAS_X11)
    endif()

    if(BUILD_TESTING)
        add_test(NAME installed.cpp${level} COMMAND ${client})
        set_tests_properties(installed.cpp${level} PROPERTIES TIMEOUT 15)
    endif()
endforeach()
