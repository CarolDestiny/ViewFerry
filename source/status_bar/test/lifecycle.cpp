// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/main_windows.hpp>
#include <view_ferry/status_bar.hpp>

int main() {
    using namespace view_ferry;
    MainWindows window;
    StatusBar status;
    if (window.construct() != ErrorCode::SUCCESS ||
        window.attach(status) != ErrorCode::SUCCESS ||
        status.set_text("Working") != ErrorCode::SUCCESS ||
        status.set_progress(50) != ErrorCode::SUCCESS ||
        window.detach(status) != ErrorCode::SUCCESS ||
        window.destruct() != ErrorCode::SUCCESS) {
        return 1;
    }
    std::string text;
    return status.text(text) == ErrorCode::SUCCESS && text == "Working" ? 0 : 2;
}
