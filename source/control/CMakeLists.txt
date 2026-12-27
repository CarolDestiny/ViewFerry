# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_control
    include/view_ferry/control.hpp
    include/view_ferry/shared_control.hpp
    src/control_backend.hpp
    src/control.cpp
    src/control_drawing.cpp
    src/control_input.cpp
    include/view_ferry/theme.hpp
    src/control_theme.cpp
    src/control_geometry.cpp
    src/control_visibility.cpp
    src/control_enabled.cpp
    src/shared_control.cpp)
add_library(ViewFerry::control ALIAS view_ferry_control)
target_include_directories(view_ferry_control PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_control PUBLIC cxx_std_11)
target_link_libraries(view_ferry_control PUBLIC ViewFerry::error ViewFerry::drawing
    PRIVATE Threads::Threads)
if(WIN32)
    target_sources(view_ferry_control PRIVATE
        include/view_ferry/d2d1_control.hpp
        src/win32_d2d1/d2d1_control.cpp
        src/win32_d2d1/control_background.hpp
        src/win32_d2d1/control_input.cpp
        src/win32_d2d1/control_lifetime.cpp
        src/win32_d2d1/control_messages.cpp
        src/win32_d2d1/control_paint.cpp)
    target_link_libraries(view_ferry_control PRIVATE user32 gdi32 d2d1 dwrite imm32)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_control PRIVATE
        include/view_ferry/cairo_control.hpp
        src/x11_cairo/cairo_control.cpp
        src/x11_cairo/control_input.cpp
        src/x11_cairo/control_lifetime.cpp
        src/x11_cairo/control_paint.cpp
        src/x11_cairo/control_paint.hpp)
    target_compile_definitions(view_ferry_control PUBLIC VIEW_FERRY_HAS_CAIRO=1)
    target_link_libraries(view_ferry_control
        PUBLIC PkgConfig::ViewFerryCairo PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_control_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_control_header_test PRIVATE ViewFerry::control)
    add_executable(vf_control_properties_test test/properties.cpp)
    target_link_libraries(vf_control_properties_test PRIVATE ViewFerry::control)
    add_test(NAME control.properties COMMAND vf_control_properties_test)

    add_executable(vf_control_shared_fields_test test/shared_fields.cpp)
    target_link_libraries(vf_control_shared_fields_test PRIVATE
        ViewFerry::control Threads::Threads)
    add_test(NAME control.shared_fields COMMAND vf_control_shared_fields_test)

    if(VIEW_FERRY_X11)
        add_executable(vf_cairo_control_test test/cairo_control.cpp)
        target_link_libraries(vf_cairo_control_test PRIVATE ViewFerry::main_windows
            ViewFerry::control PkgConfig::ViewFerryX11)
        add_test(NAME control.cairo COMMAND vf_cairo_control_test)
        set_tests_properties(control.cairo PROPERTIES TIMEOUT 20)
    endif()
    if(WIN32 OR VIEW_FERRY_X11)
        add_executable(vf_control_shared_fields_native_test
            test/shared_fields_native.cpp)
        target_link_libraries(vf_control_shared_fields_native_test PRIVATE
            ViewFerry::main_windows Threads::Threads)
        add_test(NAME control.shared_fields_native
            COMMAND vf_control_shared_fields_native_test)
        set_tests_properties(control.shared_fields_native PROPERTIES TIMEOUT 15)
    endif()
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND WIN32)
    add_executable(vf_control_ime_reentry_test test/ime_reentry.cpp)
    target_link_libraries(vf_control_ime_reentry_test PRIVATE ViewFerry::main_windows)
    add_test(NAME control.ime_reentry COMMAND vf_control_ime_reentry_test)
    set_tests_properties(control.ime_reentry PROPERTIES TIMEOUT 15)

    add_executable(vf_d2d1_control_test test/d2d1_control.cpp)
    target_link_libraries(vf_d2d1_control_test PRIVATE ViewFerry::main_windows)
    add_test(NAME control.d2d1 COMMAND vf_d2d1_control_test)
    set_tests_properties(control.d2d1 PROPERTIES TIMEOUT 15)
    add_executable(vf_d2d_factory_test test/d2d_factory.cpp)
    target_link_libraries(vf_d2d_factory_test PRIVATE ViewFerry::main_windows)
    add_test(NAME control.d2d_factory COMMAND vf_d2d_factory_test)
    add_test(NAME control.d2d_window_resources COMMAND vf_d2d_factory_test --shared)
    set_tests_properties(control.d2d_factory control.d2d_window_resources
        PROPERTIES TIMEOUT 15)

    add_executable(vf_render_recovery_test test/render_recovery.cpp)
    target_link_libraries(vf_render_recovery_test PRIVATE
        ViewFerry::main_windows ViewFerry::image)
    add_test(NAME control.render_recovery COMMAND vf_render_recovery_test)
endif()
