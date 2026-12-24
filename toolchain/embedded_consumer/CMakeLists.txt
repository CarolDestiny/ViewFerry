# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.21)
project(ViewFerryEmbeddedConsumer LANGUAGES CXX)

if(BUILD_SHARED_LIBS)
    set(host_library_type SHARED_LIBRARY)
else()
    set(host_library_type STATIC_LIBRARY)
endif()

add_subdirectory(../.. view_ferry)

foreach(module IN ITEMS drawing control main_windows)
    get_target_property(library_type ViewFerry::${module} TYPE)
    if(NOT library_type STREQUAL "STATIC_LIBRARY")
        message(FATAL_ERROR "Expected static ViewFerry::${module}, found ${library_type}")
    endif()
endforeach()

file(CONFIGURE OUTPUT host.cpp CONTENT "int host_probe() { return 0; }\n")
add_library(host_library "${CMAKE_CURRENT_BINARY_DIR}/host.cpp")
set_target_properties(host_library PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS YES)
get_target_property(library_type host_library TYPE)
if(NOT library_type STREQUAL host_library_type)
    message(FATAL_ERROR "Expected ${host_library_type} for the host, found ${library_type}")
endif()

add_executable(view_ferry_embedded_consumer ../installed_consumer/main.cpp)
set_target_properties(view_ferry_embedded_consumer PROPERTIES
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_compile_definitions(view_ferry_embedded_consumer PRIVATE VF_CONSUMER_CXX_LEVEL=17)
target_link_libraries(view_ferry_embedded_consumer PRIVATE
    host_library ViewFerry::main_windows ViewFerry::button)
