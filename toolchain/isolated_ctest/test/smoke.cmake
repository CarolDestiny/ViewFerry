# SPDX-License-Identifier: Apache-2.0

set(log "${smoke_dir}/ctest log.txt")
execute_process(
    COMMAND "${launcher}" "${log}" "${ctest}" --test-dir "${smoke_dir}" -V
    RESULT_VARIABLE result TIMEOUT 20)
if(EXISTS "${log}")
    file(READ "${log}" output)
endif()
if(NOT result STREQUAL "0" OR NOT output MATCHES
        "Test desktop .*ViewFerryTests_.*input desktop" OR NOT output MATCHES
        "Created a hidden window on the test desktop")
    message(FATAL_ERROR "Isolated CTest failed (${result})\n${output}")
endif()

execute_process(
    COMMAND "${launcher}" "${smoke_dir}/exit log.txt" "${CMAKE_COMMAND}" -E false
    RESULT_VARIABLE result TIMEOUT 5)
if(NOT result STREQUAL "1")
    message(FATAL_ERROR "Expected the child exit code 1, received ${result}")
endif()
