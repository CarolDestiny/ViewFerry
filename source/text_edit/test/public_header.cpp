// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/text_edit.hpp>

int main() {
    view_ferry::TextEdit edit;
    return edit.set_text("") == view_ferry::ErrorCode::SUCCESS ? 0 : 1;
}
