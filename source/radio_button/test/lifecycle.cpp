// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/radio_button.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    view_ferry::RadioButton box;
    view_ferry::MainWindows window;
    bool checked = false;
    VF_CHECK(box.set_checked(true) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(window.attach(box) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(box.is_checked(checked) == view_ferry::ErrorCode::SUCCESS && checked);
    VF_CHECK(box.set_text("Network") == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(window.detach(box) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(box.is_attached(checked) == view_ferry::ErrorCode::SUCCESS && !checked);
    VF_CHECK(window.destruct() == view_ferry::ErrorCode::SUCCESS);
    return 0;
}
