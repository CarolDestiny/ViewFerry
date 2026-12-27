# SPDX-License-Identifier: Apache-2.0

add_executable(view_ferry_display_check display_check.cpp report.cpp report.hpp)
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
