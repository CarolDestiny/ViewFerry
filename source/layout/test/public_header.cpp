// SPDX-License-Identifier: Apache-2.0
#include <view_ferry/layout.hpp>
int main() {
    view_ferry::LayoutConstraints constraints;
    view_ferry::LayoutRect parent{0, 0, 100, 80};
    view_ferry::LayoutRect result;
    return view_ferry::layout_resolve(parent, constraints, result) ==
                       view_ferry::ErrorCode::SUCCESS &&
                   result.width == 100 && result.height == 80
               ? 0
               : 1;
}
