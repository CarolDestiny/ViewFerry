# SPDX-License-Identifier: Apache-2.0

find_package(OpenSSL 3 REQUIRED COMPONENTS SSL Crypto)
find_package(Threads REQUIRED)

add_library(vf_remote_example STATIC tls.cpp stream.cpp station.cpp client.cpp activity.cpp)
target_compile_features(vf_remote_example PUBLIC cxx_std_11)
target_link_libraries(vf_remote_example PUBLIC
    ViewFerry::main_windows ViewFerry::button ViewFerry::check_box
    ViewFerry::label ViewFerry::progress_bar ViewFerry::remote
    ViewFerry::observation_view Threads::Threads
    PRIVATE OpenSSL::SSL OpenSSL::Crypto)
if(WIN32)
    target_link_libraries(vf_remote_example PRIVATE ws2_32 crypt32)
endif()
if(MSVC)
    target_compile_definitions(vf_remote_example PRIVATE NOMINMAX)
    target_compile_options(vf_remote_example PRIVATE /utf-8)
endif()

add_executable(view_ferry_remote_demo main.cpp)
set_target_properties(view_ferry_remote_demo PROPERTIES OUTPUT_NAME view_ferry_remote)
target_link_libraries(view_ferry_remote_demo PRIVATE vf_remote_example)
if(VIEW_FERRY_INSTALL AND NOT PROJECT_NAME STREQUAL "ViewFerryExamples")
    install(TARGETS view_ferry_remote_demo RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()

if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME remote.cli COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_cli.py"
        "$<TARGET_FILE:view_ferry_remote_demo>")
    add_test(NAME remote.demo COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/demo.py" --smoke
        --exe "$<TARGET_FILE:view_ferry_remote_demo>")
    set_tests_properties(remote.cli remote.demo PROPERTIES TIMEOUT 60)
endif()

if(BUILD_TESTING AND NOT PROJECT_NAME STREQUAL "ViewFerryExamples")
    foreach(probe IN ITEMS tls stream station)
        add_executable(vf_remote_${probe}_test ../test/remote_${probe}.cpp)
        target_link_libraries(vf_remote_${probe}_test PRIVATE vf_remote_example)
    endforeach()
    target_link_libraries(vf_remote_tls_test PRIVATE OpenSSL::SSL OpenSSL::Crypto)
    if(WIN32)
        target_link_libraries(vf_remote_tls_test PRIVATE ws2_32)
    endif()
    add_test(NAME remote.stream COMMAND vf_remote_stream_test)
    add_test(NAME remote.publisher COMMAND vf_remote_stream_test --host)
    foreach(probe IN ITEMS tls station)
        add_test(NAME remote.${probe}
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../test/with_certs.py"
                "$<TARGET_FILE:vf_remote_${probe}_test>")
    endforeach()
    set_tests_properties(remote.stream remote.publisher remote.tls remote.station
        PROPERTIES TIMEOUT 60)
endif()
