// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/text_edit.hpp>

int main() {
    view_ferry::TextEdit edit;
    return edit.set_text_if_changed("") == view_ferry::ErrorCode::SUCCESS ? 0
                                                                          : 1;
}
