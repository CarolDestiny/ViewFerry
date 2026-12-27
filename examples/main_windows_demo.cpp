// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/main_windows.hpp>

int main() {
    view_ferry::MainWindows window;
    if (window.construct() != view_ferry::ErrorCode::SUCCESS) {
        return 1;
    }
    if (window.show() != view_ferry::ErrorCode::SUCCESS) {
        window.destruct();
        return 1;
    }

    if (window.wait_closed() != view_ferry::ErrorCode::SUCCESS) {
        return 1;
    }

    return window.destruct() == view_ferry::ErrorCode::SUCCESS ? 0 : 1;
}
