// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/toggle_switch.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    view_ferry::ToggleSwitch value;
    view_ferry::MainWindows window;
    bool checked = false;
    VF_CHECK(value.set_checked(true) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(window.attach(value) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(value.is_checked(checked) == view_ferry::ErrorCode::SUCCESS && checked);
    VF_CHECK(window.detach(value) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(value.is_attached(checked) == view_ferry::ErrorCode::SUCCESS && !checked);
    VF_CHECK(window.destruct() == view_ferry::ErrorCode::SUCCESS);
    return 0;
}
