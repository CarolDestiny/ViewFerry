// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/label.hpp>

int main() {
    view_ferry::Label label;
    return label.set_text("header") == view_ferry::ErrorCode::SUCCESS ? 0 : 1;
}
