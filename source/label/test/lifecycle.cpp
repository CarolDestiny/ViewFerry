// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    MainWindows window;
    Label label;
    std::string value;
    VF_CHECK(label.set_text("before attach") == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(label) == ErrorCode::SUCCESS);
    VF_CHECK(label.text(value) == ErrorCode::SUCCESS && value == "before attach");
    VF_CHECK(label.set_text("after attach") == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(label) == ErrorCode::SUCCESS);
    VF_CHECK(label.text(value) == ErrorCode::SUCCESS && value == "after attach");
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
