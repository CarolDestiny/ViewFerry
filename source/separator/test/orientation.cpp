// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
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
    Separator separator;
    SeparatorOrientation value = SeparatorOrientation::VERTICAL;
    VF_CHECK(separator.orientation(value) == ErrorCode::SUCCESS &&
             value == SeparatorOrientation::HORIZONTAL);
    VF_CHECK(separator.set_orientation(SeparatorOrientation::VERTICAL) ==
             ErrorCode::SUCCESS);
    VF_CHECK(separator.orientation(value) == ErrorCode::SUCCESS &&
             value == SeparatorOrientation::VERTICAL);
    VF_CHECK(separator.set_orientation(static_cast<SeparatorOrientation>(99)) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(separator.orientation(value) == ErrorCode::SUCCESS &&
             value == SeparatorOrientation::VERTICAL);
    return 0;
}
