# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_drawing
    include/view_ferry/drawing.hpp
    src/surface.cpp
    src/shapes.cpp
    src/text.cpp)
add_library(ViewFerry::drawing ALIAS view_ferry_drawing)
target_include_directories(view_ferry_drawing PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_drawing PUBLIC cxx_std_11)
target_link_libraries(view_ferry_drawing PUBLIC ViewFerry::error)

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_executable(vf_drawing_test test/pixels.cpp)
    target_link_libraries(vf_drawing_test PRIVATE ViewFerry::drawing)
    add_test(NAME drawing.reference_pixels COMMAND vf_drawing_test)

    add_executable(vf_drawing_visual_test test/visual.cpp)
    target_link_libraries(vf_drawing_visual_test PRIVATE ViewFerry::drawing)
    add_test(NAME drawing.visual COMMAND vf_drawing_visual_test)
    set_tests_properties(drawing.reference_pixels PROPERTIES
        LABELS "drawing;reference_renderer")
    set_tests_properties(drawing.visual PROPERTIES
        LABELS "drawing;visual_consistency")
endif()
