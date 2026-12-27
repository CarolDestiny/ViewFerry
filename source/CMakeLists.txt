# SPDX-License-Identifier: Apache-2.0

find_package(Threads REQUIRED)

if(WIN32)
    # The Windows SDK uses static libraries. Keep this default local to the
    # module tree so a parent project's library types follow its own setting.
    set(BUILD_SHARED_LIBS OFF)
endif()

if(VIEW_FERRY_X11)
    # Keep the private backend layout consistent across the control modules.
    add_compile_definitions(VIEW_FERRY_X11)
endif()

if(MSVC)
    # Keep Windows min/max macros and the host code page out of module builds.
    add_compile_definitions(NOMINMAX)
    add_compile_options(/utf-8)
endif()

# Each module owns its build rules. Only public modules enter the export set.
set(view_ferry_modules
    error
    drawing
    layout
    control
    main_windows
    model
    button
    text_edit
    progress_bar
    label
    separator
    image
    check_box
    toggle_switch
    radio_button
    combo_box
    slider
    binding
    panel
    scroll_view
    tab_view
    toolbar
    status_bar
    list_view
    menu
    dialog
    observation
    observation_view
    remote)

foreach(module IN LISTS view_ferry_modules)
    add_subdirectory("${module}")
    if(VIEW_FERRY_INSTALL)
        set_target_properties(view_ferry_${module} PROPERTIES EXPORT_NAME "${module}")
        install(TARGETS view_ferry_${module} EXPORT ViewFerryTargets
            INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
        install(DIRECTORY "${module}/include/view_ferry"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
            FILES_MATCHING PATTERN "*.hpp")
    endif()
endforeach()
