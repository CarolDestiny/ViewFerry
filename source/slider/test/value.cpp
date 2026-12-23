// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <view_ferry/slider.hpp>
#define VF_CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Line %d\n", __LINE__); return 1; } } while (false)
int main() {
    using namespace view_ferry;
    Slider slider;
    int minimum = -1, maximum = -1, value = -1;
    unsigned int step = 0;
    SliderOrientation orientation = SliderOrientation::VERTICAL;
    VF_CHECK(slider.range(minimum, maximum) == ErrorCode::SUCCESS && minimum == 0 && maximum == 100);
    VF_CHECK(slider.value(value) == ErrorCode::SUCCESS && value == 0);
    VF_CHECK(slider.set_range(10, 20) == ErrorCode::SUCCESS);
    VF_CHECK(slider.set_value(100) == ErrorCode::SUCCESS && slider.value(value) == ErrorCode::SUCCESS && value == 20);
    VF_CHECK(slider.set_step(0) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(slider.set_step(3) == ErrorCode::SUCCESS && slider.step(step) == ErrorCode::SUCCESS && step == 3);
    VF_CHECK(slider.set_orientation(SliderOrientation::VERTICAL) == ErrorCode::SUCCESS && slider.orientation(orientation) == ErrorCode::SUCCESS && orientation == SliderOrientation::VERTICAL);
    VF_CHECK(slider.set_orientation(static_cast<SliderOrientation>(99)) == ErrorCode::INVALID_ARGUMENT);
    return 0;
}
