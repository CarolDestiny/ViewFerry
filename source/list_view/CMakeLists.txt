# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_list_view
    include/view_ferry/list_view.hpp
    src/list_view.cpp
    src/list_view_impl.hpp
    docs/README.md
    docs/zh/README.md)
add_library(ViewFerry::list_view ALIAS view_ferry_list_view)
target_include_directories(view_ferry_list_view PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_list_view PRIVATE ../control/src)
target_compile_features(view_ferry_list_view PUBLIC cxx_std_11)
target_link_libraries(view_ferry_list_view PUBLIC ViewFerry::control ViewFerry::model)
if(WIN32)
    target_sources(view_ferry_list_view PRIVATE
        src/win32/list_view_notifications.cpp
        src/win32/list_view_paint.cpp)
    target_link_libraries(view_ferry_list_view PRIVATE comctl32 d2d1 dwrite)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_list_view PRIVATE
        src/x11_cairo/list_view_input.cpp
        src/x11_cairo/list_view_notifications.cpp
        src/x11_cairo/list_view_paint.cpp)
    target_link_libraries(view_ferry_list_view PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_list_view_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_list_view_header_test PRIVATE ViewFerry::list_view)
    add_executable(vf_list_view_value_test test/value.cpp)
    target_link_libraries(vf_list_view_value_test PRIVATE ViewFerry::list_view)
    add_test(NAME list_view.value COMMAND vf_list_view_value_test)
    add_executable(vf_list_view_selection_test test/selection.cpp)
    target_link_libraries(vf_list_view_selection_test PRIVATE
        ViewFerry::list_view Threads::Threads)
    add_test(NAME list_view.selection COMMAND vf_list_view_selection_test)
    set_tests_properties(list_view.selection PROPERTIES TIMEOUT 15)
    if(WIN32)
        target_link_libraries(vf_list_view_selection_test PRIVATE
            ViewFerry::main_windows)
        add_test(NAME list_view.selection_window
            COMMAND vf_list_view_selection_test --window)
        set_tests_properties(list_view.selection_window PROPERTIES TIMEOUT 15)
        add_executable(vf_list_view_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_list_view_lifecycle_test PRIVATE
            ViewFerry::list_view ViewFerry::main_windows)
        add_test(NAME list_view.lifecycle COMMAND vf_list_view_lifecycle_test)
        add_executable(vf_list_view_scrolling_test test/scrolling.cpp)
        target_link_libraries(vf_list_view_scrolling_test PRIVATE
            ViewFerry::list_view ViewFerry::main_windows ViewFerry::scroll_view)
        add_test(NAME list_view.scrolling COMMAND vf_list_view_scrolling_test)
        set_tests_properties(list_view.lifecycle list_view.scrolling
            PROPERTIES TIMEOUT 10)
    elseif(VIEW_FERRY_X11)
        target_link_libraries(vf_list_view_selection_test PRIVATE
            ViewFerry::main_windows)
        add_test(NAME list_view.selection_window
            COMMAND vf_list_view_selection_test --window)
        set_tests_properties(list_view.selection_window PROPERTIES TIMEOUT 15)
        add_executable(vf_list_view_x11_test test/x11_interaction.cpp)
        target_link_libraries(vf_list_view_x11_test PRIVATE
            ViewFerry::list_view ViewFerry::main_windows PkgConfig::ViewFerryX11)
        add_test(NAME list_view.x11_interaction COMMAND vf_list_view_x11_test)
        set_tests_properties(list_view.x11_interaction PROPERTIES TIMEOUT 15)
        add_executable(vf_list_view_x11_notifications_test
            test/x11_notifications.cpp)
        target_link_libraries(vf_list_view_x11_notifications_test PRIVATE
            ViewFerry::list_view ViewFerry::main_windows PkgConfig::ViewFerryX11)
        add_test(NAME list_view.x11_notifications
            COMMAND vf_list_view_x11_notifications_test)
        set_tests_properties(list_view.x11_notifications PROPERTIES TIMEOUT 15)
    endif()
endif()
