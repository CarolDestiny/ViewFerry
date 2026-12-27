# SPDX-License-Identifier: Apache-2.0

add_subdirectory(display_check)

if(NOT BUILD_TESTING)
    return()
endif()

# A throwaway dependency to exercise mixed language modes, not the GUI library.
add_library(vf_probe STATIC backend.cpp)
target_compile_features(vf_probe PRIVATE cxx_std_20 INTERFACE cxx_std_11)
set_target_properties(vf_probe PROPERTIES
    CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_link_libraries(vf_probe PRIVATE user32 d2d1)

# MSVC has no strict C++11 mode. Do not report its C++14 test as C++11.
if(MSVC)
    set(oldest 14)
else()
    set(oldest 11)
endif()

foreach(level IN ITEMS ${oldest} 17)
    set(client vf_client_${level})
    add_executable(${client} consumer.cpp)
    set_target_properties(${client} PROPERTIES
        CXX_STANDARD ${level} CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_compile_definitions(${client} PRIVATE VF_PROBE_LEVEL=${level})
    target_link_libraries(${client} PRIVATE vf_probe ViewFerry::control
        ViewFerry::main_windows ViewFerry::model ViewFerry::progress_bar
        ViewFerry::binding ViewFerry::combo_box ViewFerry::radio_button
        ViewFerry::menu ViewFerry::dialog ViewFerry::list_view
        ViewFerry::panel ViewFerry::scroll_view ViewFerry::label)
    add_test(NAME toolchain.cpp${level} COMMAND ${client})
    set_tests_properties(toolchain.cpp${level} PROPERTIES TIMEOUT 15)
endforeach()

# Reconfigure as a separate host project with shared libraries enabled.
set(embedded_generator_args -G "${CMAKE_GENERATOR}")
if(CMAKE_GENERATOR_PLATFORM)
    list(APPEND embedded_generator_args -A "${CMAKE_GENERATOR_PLATFORM}")
endif()
if(CMAKE_GENERATOR_TOOLSET)
    list(APPEND embedded_generator_args -T "${CMAKE_GENERATOR_TOOLSET}")
endif()
foreach(setting IN ITEMS CMAKE_GENERATOR_INSTANCE CMAKE_CXX_COMPILER
        CMAKE_MAKE_PROGRAM CMAKE_TOOLCHAIN_FILE)
    if(${setting})
        list(APPEND embedded_generator_args "-D${setting}=${${setting}}")
    endif()
endforeach()
add_test(NAME toolchain.embedded_host_shared
    COMMAND "${CMAKE_COMMAND}"
        -S "${CMAKE_CURRENT_SOURCE_DIR}/embedded_consumer"
        -B "${CMAKE_CURRENT_BINARY_DIR}/embedded_consumer"
        ${embedded_generator_args} -DBUILD_SHARED_LIBS=ON)
set_tests_properties(toolchain.embedded_host_shared PROPERTIES TIMEOUT 60)

# Manual experiment. Timing depends on the desktop and display driver.
add_executable(vf_present_benchmark EXCLUDE_FROM_ALL present_benchmark.cpp)
target_link_libraries(vf_present_benchmark PRIVATE
    ViewFerry::main_windows ViewFerry::progress_bar dwmapi)
