# SPDX-License-Identifier: Apache-2.0

file(MAKE_DIRECTORY "${output}")
set(report "${output}/display check report.txt")
set(log "${output}/display check private desktop.log")

execute_process(COMMAND "${launcher}" "${log}" "${app}"
    --smoke --report "${report}" RESULT_VARIABLE status)
if(NOT status STREQUAL "0")
    if(EXISTS "${log}")
        file(READ "${log}" details)
    endif()
    message(FATAL_ERROR "Display check exited ${status}\n${details}")
endif()

file(READ "${report}" body)
foreach(line IN ITEMS
        "Mode: synthetic private-desktop smoke"
        "captured before release=1, capture gone=1"
        "Physical input: NOT COVERED"
        "edge resize"
        "distinct progress values painted="
        "Physical cross-monitor appearance: NOT COVERED"
        "display scanout are NOT MEASURED"
        "application paint completion interval: n=")
    string(FIND "${body}" "${line}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "Display check report is missing '${line}'")
    endif()
endforeach()
