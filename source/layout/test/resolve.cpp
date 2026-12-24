// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <iostream>
#include <limits>
#include <view_ferry/layout.hpp>
#define VF_CHECK(expression)                                           \
    do {                                                               \
        if (!(expression)) {                                           \
            std::cerr << "check failed: " << #expression << std::endl; \
            return 1;                                                  \
        }                                                              \
    } while (false)
int main() {
    using namespace view_ferry;
    const LayoutRect parent{10, 20, 200, 100};
    LayoutRect result{1, 2, 3, 4};
    LayoutConstraints constraints;
    constraints.left = layout_pixels(10.0f);
    constraints.top = layout_pixels(5.0f);
    constraints.width = layout_pixels(80.0f);
    constraints.height = layout_percent(50.0f);
    VF_CHECK(layout_resolve(parent, constraints, result) == ErrorCode::SUCCESS);
    VF_CHECK(result.x == 20 && result.y == 25 && result.width == 80 &&
             result.height == 50);

    constraints = LayoutConstraints();
    constraints.left = layout_pixels(8.0f);
    constraints.right = layout_pixels(12.0f);
    constraints.top = layout_percent(10.0f);
    constraints.bottom = layout_percent(20.0f);
    constraints.width = layout_stretch();
    constraints.height = layout_auto();
    VF_CHECK(layout_resolve(parent, constraints, result) == ErrorCode::SUCCESS);
    VF_CHECK(result.x == 18 && result.y == 30 && result.width == 180 &&
             result.height == 70);

    constraints = LayoutConstraints();
    constraints.right = layout_pixels(15.0f);
    constraints.bottom = layout_pixels(10.0f);
    constraints.width = layout_pixels(40.0f);
    constraints.height = layout_pixels(30.0f);
    VF_CHECK(layout_resolve(parent, constraints, result) == ErrorCode::SUCCESS);
    VF_CHECK(result.x == 155 && result.y == 80 && result.width == 40 &&
             result.height == 30);

    const LayoutRect before = result;
    constraints.width = layout_percent(101.0f);
    VF_CHECK(layout_resolve(parent, constraints, result) ==
                 ErrorCode::INVALID_ARGUMENT &&
             result.x == before.x && result.width == before.width);
    constraints.width = layout_pixels(-1.0f);
    VF_CHECK(layout_resolve(parent, constraints, result) ==
             ErrorCode::INVALID_ARGUMENT);
    constraints.width = layout_stretch();
    constraints.left = layout_pixels(120.0f);
    constraints.right = layout_pixels(90.0f);
    VF_CHECK(layout_resolve(parent, constraints, result) ==
             ErrorCode::INVALID_ARGUMENT);
    constraints = LayoutConstraints();
    constraints.width = layout_pixels(std::nanf(""));
    VF_CHECK(layout_resolve(parent, constraints, result) ==
             ErrorCode::INVALID_ARGUMENT);
    constraints = LayoutConstraints();
    constraints.left = layout_stretch();
    VF_CHECK(layout_resolve(parent, constraints, result) ==
             ErrorCode::INVALID_ARGUMENT);
    constraints = LayoutConstraints();
    constraints.left =
        layout_pixels(static_cast<float>((std::numeric_limits<int>::max)()));
    constraints.width = layout_pixels(1.0f);
    VF_CHECK(layout_resolve(LayoutRect{1, 0, 10, 10}, constraints, result) ==
             ErrorCode::INVALID_ARGUMENT);
    constraints = LayoutConstraints();
    constraints.width = layout_content();
    constraints.height = layout_content();
    constraints.margin = {5, 3, 7, 11};
    constraints.min_width = 60;
    constraints.max_height = 30;
    constraints.horizontal_alignment = LayoutAlignment::CENTER;
    constraints.vertical_alignment = LayoutAlignment::END;
    VF_CHECK(layout_resolve(parent, constraints, LayoutSize{42, 55}, result) ==
                 ErrorCode::SUCCESS &&
             result.x == 79 && result.y == 79 && result.width == 60 &&
             result.height == 30);
    constraints.left = layout_pixels(12);
    constraints.right = layout_pixels(4);
    VF_CHECK(layout_resolve(parent, constraints, LayoutSize{42, 55}, result) ==
                 ErrorCode::SUCCESS &&
             result.x == 83);
    constraints.max_width = 59;
    VF_CHECK(layout_validate(constraints) == ErrorCode::INVALID_ARGUMENT);
    constraints = LayoutConstraints();
    constraints.left = layout_pixels(160);
    constraints.right = layout_pixels(60);
    VF_CHECK(layout_resolve(parent, constraints, LayoutSize{}, result) ==
                 ErrorCode::SUCCESS &&
             result.width == 0);
    constraints.width = layout_pixels(1e30f);
    VF_CHECK(layout_validate(constraints) == ErrorCode::INVALID_ARGUMENT);
    return 0;
}
