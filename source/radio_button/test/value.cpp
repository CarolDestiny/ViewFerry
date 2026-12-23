// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <view_ferry/radio_button.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    view_ferry::RadioButton box;
    bool checked = true;
    std::string text = "unchanged";
    VF_CHECK(box.is_checked(checked) == view_ferry::ErrorCode::SUCCESS && !checked);
    VF_CHECK(box.set_checked(true) == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(box.is_checked(checked) == view_ferry::ErrorCode::SUCCESS && checked);
    VF_CHECK(box.set_text("Enable feature") == view_ferry::ErrorCode::SUCCESS);
    VF_CHECK(box.text(text) == view_ferry::ErrorCode::SUCCESS && text == "Enable feature");
    VF_CHECK(box.set_text(std::string("bad\xFF", 4)) ==
             view_ferry::ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(box.text(text) == view_ferry::ErrorCode::SUCCESS && text == "Enable feature");
    return 0;
}
