// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <vector>

#include <view_ferry/image.hpp>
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
    Image image;
    const std::vector<std::uint8_t> pixels = {0, 0, 255, 255};
    Size size = {};
    bool present = false;
    VF_CHECK(image.set_pixels({1, 1}, pixels) == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(image) == ErrorCode::SUCCESS);
    VF_CHECK(image.has_image(present) == ErrorCode::SUCCESS && present);
    VF_CHECK(image.image_size(size) == ErrorCode::SUCCESS && size.width == 1 &&
             size.height == 1);
    VF_CHECK(image.clear() == ErrorCode::SUCCESS);
    VF_CHECK(image.has_image(present) == ErrorCode::SUCCESS && !present);
    VF_CHECK(window.detach(image) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
