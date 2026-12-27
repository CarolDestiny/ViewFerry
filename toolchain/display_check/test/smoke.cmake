# SPDX-License-Identifier: Apache-2.0

file(MAKE_DIRECTORY "${output}")
set(report "${output}/display check report.txt")
set(log "${output}/display check private desktop.log")

# The staged report must replace an existing destination on success.
file(WRITE "${report}" "previous report\n")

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
        "Paint measurement: "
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

# A path with a regular file as its parent is unwritable without modifying
# that file. Exercise the early failure and verify the old report survives.
execute_process(COMMAND "${launcher}" "${output}/blocked destination.log" "${app}"
    --smoke --report "${report}/blocked.txt" RESULT_VARIABLE blocked)
file(READ "${output}/blocked destination.log" details)
file(READ "${report}" retained)
if(NOT blocked STREQUAL "1" OR NOT details MATCHES "Could not prepare report"
        OR NOT retained STREQUAL body)
    message(FATAL_ERROR "Invalid report destination was not handled safely\n${details}")
endif()
file(GLOB stages "${report}.stage-*")
if(stages)
    message(FATAL_ERROR "A completed run left report staging files: ${stages}")
endif()
