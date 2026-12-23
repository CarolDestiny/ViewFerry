// SPDX-License-Identifier: Apache-2.0

#include <string>

#include <view_ferry/status_bar.hpp>

int main() {
    using namespace view_ferry;
    StatusBar status;
    std::string text;
    unsigned int progress = 0;
    bool visible = true;
    if (status.text(text) != ErrorCode::SUCCESS || !text.empty() ||
        status.progress(progress) != ErrorCode::SUCCESS || progress != 0 ||
        status.is_progress_visible(visible) != ErrorCode::SUCCESS || visible) {
        return 1;
    }
    if (status.set_text("Ready") != ErrorCode::SUCCESS ||
        status.set_progress(140) != ErrorCode::SUCCESS ||
        status.set_progress_visible(true) != ErrorCode::SUCCESS ||
        status.text(text) != ErrorCode::SUCCESS || text != "Ready" ||
        status.progress(progress) != ErrorCode::SUCCESS || progress != 100 ||
        status.is_progress_visible(visible) != ErrorCode::SUCCESS || !visible) {
        return 2;
    }
    if (status.set_progress_visible(false) != ErrorCode::SUCCESS ||
        status.is_progress_visible(visible) != ErrorCode::SUCCESS || visible) {
        return 3;
    }
    return 0;
}
