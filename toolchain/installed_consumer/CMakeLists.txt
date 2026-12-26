# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.21)
project(ViewFerryInstalledConsumer LANGUAGES CXX)

find_package(ViewFerry CONFIG REQUIRED)
include(CTest)

if(BUILD_TESTING)
    # Exercise version matching only against the SDK chosen above.
    find_package(ViewFerry 0.1.0 EXACT CONFIG REQUIRED
        PATHS "${ViewFerry_DIR}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)

    # A separate result name preserves the successful ViewFerry_DIR cache.
    find_package(ViewFerryIncompatible 0.0.9 CONFIG QUIET
        NAMES ViewFerry CONFIGS ViewFerryConfig.cmake
        PATHS "${ViewFerry_DIR}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
    if(ViewFerryIncompatible_FOUND OR
       NOT ViewFerryIncompatible_CONSIDERED_CONFIGS STREQUAL ViewFerry_CONFIG)
        message(FATAL_ERROR
            "The installed ViewFerry SDK must reject a request for 0.0.9")
    endif()
endif()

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
    set(custom_model view_ferry_custom_model_${level})
    add_executable(${custom_model} custom_model.cpp)
    target_link_libraries(${custom_model} PRIVATE
        ViewFerry::binding ViewFerry::list_view ViewFerry::menu ViewFerry::combo_box)
    foreach(target IN ITEMS ${client} ${custom_model})
        set_target_properties(${target} PROPERTIES
            CXX_STANDARD ${level} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO
            NO_SYSTEM_FROM_IMPORTED YES)
        if(NOT MSVC AND CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
            target_compile_options(${target} PRIVATE -pedantic-errors)
        endif()
    endforeach()
    target_compile_definitions(${client} PRIVATE VF_CONSUMER_CXX_LEVEL=${level})
    if(VIEW_FERRY_X11)
        target_compile_definitions(${client} PRIVATE VF_CONSUMER_HAS_X11)
    endif()

    if(BUILD_TESTING)
        add_test(NAME installed.model_cpp${level} COMMAND ${custom_model})
        set_tests_properties(installed.model_cpp${level} PROPERTIES TIMEOUT 15)
        add_test(NAME installed.cpp${level} COMMAND ${client})
        set_tests_properties(installed.cpp${level} PROPERTIES TIMEOUT 15)
    endif()
endforeach()
