# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_image
    include/view_ferry/image.hpp
    docs/README.md
    docs/zh/README.md
    src/image.cpp
    src/image_impl.hpp)
add_library(ViewFerry::image ALIAS view_ferry_image)
target_include_directories(view_ferry_image PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_include_directories(view_ferry_image PRIVATE ../control/src)
target_compile_features(view_ferry_image PUBLIC cxx_std_11)
target_link_libraries(view_ferry_image PUBLIC ViewFerry::control)
if(WIN32)
    target_sources(view_ferry_image PRIVATE src/win32/image_paint.cpp)
    target_link_libraries(view_ferry_image PRIVATE d2d1)
elseif(VIEW_FERRY_X11)
    target_sources(view_ferry_image PRIVATE src/x11_cairo/image_paint.cpp)
    target_link_libraries(view_ferry_image PRIVATE PkgConfig::ViewFerryX11)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_image_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_image_header_test PRIVATE ViewFerry::image)
    add_executable(vf_image_pixels_test test/pixels.cpp)
    target_link_libraries(vf_image_pixels_test PRIVATE ViewFerry::image)
    add_test(NAME image.pixels COMMAND vf_image_pixels_test)
    if(WIN32 OR VIEW_FERRY_X11)
        add_executable(vf_image_lifecycle_test test/lifecycle.cpp)
        target_link_libraries(vf_image_lifecycle_test PRIVATE
            ViewFerry::image ViewFerry::main_windows)
        add_test(NAME image.lifecycle COMMAND vf_image_lifecycle_test)
        set_tests_properties(image.lifecycle PROPERTIES TIMEOUT 10)
    endif()
endif()
