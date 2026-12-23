// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/separator.hpp>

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
    Separator separator;
    SeparatorOrientation value = SeparatorOrientation::HORIZONTAL;
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(separator) == ErrorCode::SUCCESS);
    VF_CHECK(separator.set_orientation(SeparatorOrientation::VERTICAL) ==
             ErrorCode::SUCCESS);
    VF_CHECK(separator.orientation(value) == ErrorCode::SUCCESS &&
             value == SeparatorOrientation::VERTICAL);
    VF_CHECK(window.detach(separator) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
