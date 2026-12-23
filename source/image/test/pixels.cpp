// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <vector>

#include <view_ferry/image.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    Image image;
    Size size = {0, 0};
    bool present = true;
    std::vector<std::uint8_t> pixels;
    VF_CHECK(image.has_image(present) == ErrorCode::SUCCESS && !present);
    VF_CHECK(image.image_size(size) == ErrorCode::SUCCESS && size.width == 0 &&
             size.height == 0);
    VF_CHECK(image.set_pixels({2, 2}, std::vector<std::uint8_t>(15, 0)) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(image.set_pixels({0, 2}, std::vector<std::uint8_t>(8, 0)) ==
             ErrorCode::INVALID_ARGUMENT);
    const std::vector<std::uint8_t> input = {0, 1, 2, 3, 4, 5, 6, 7,
                                             8, 9, 10, 11, 12, 13, 14, 15};
    VF_CHECK(image.set_pixels({2, 2}, input) == ErrorCode::SUCCESS);
    VF_CHECK(image.has_image(present) == ErrorCode::SUCCESS && present);
    VF_CHECK(image.image_size(size) == ErrorCode::SUCCESS && size.width == 2 &&
             size.height == 2);
    VF_CHECK(image.pixels(pixels) == ErrorCode::SUCCESS && pixels == input);
    VF_CHECK(image.clear() == ErrorCode::SUCCESS);
    VF_CHECK(image.has_image(present) == ErrorCode::SUCCESS && !present &&
             image.pixels(pixels) == ErrorCode::SUCCESS && pixels.empty());
    return 0;
}
