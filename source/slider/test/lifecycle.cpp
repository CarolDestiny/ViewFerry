// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/slider.hpp>
#define VF_CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Line %d\n", __LINE__); return 1; } } while (false)
int main() {
    view_ferry::Slider slider;
    view_ferry::MainWindows window;
    int value = 0;
    VF_CHECK(slider.set_value(40) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(window.attach(slider) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(slider.value(value) == view_ferry::ErrorCode::SUCCESS && value == 40);
    VF_CHECK(window.detach(slider) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == view_ferry::ErrorCode::SUCCESS);
    return 0;
}
