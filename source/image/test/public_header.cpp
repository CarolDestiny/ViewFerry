// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/image.hpp>

int main() {
    view_ferry::Image image;
    bool present = false;
    return image.has_image(present) == view_ferry::ErrorCode::SUCCESS ? 0 : 1;
}
