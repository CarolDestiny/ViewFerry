// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/separator.hpp>

int main() {
    view_ferry::Separator separator;
    return separator.set_orientation(view_ferry::SeparatorOrientation::VERTICAL) ==
                   view_ferry::ErrorCode::SUCCESS
               ? 0
               : 1;
}
