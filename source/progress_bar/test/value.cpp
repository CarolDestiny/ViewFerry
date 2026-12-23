// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/progress_bar.hpp>

int main() {
    using namespace view_ferry;
    ProgressBar progress;
    unsigned int minimum = 99;
    unsigned int maximum = 99;
    unsigned int value = 99;
    constexpr auto OK = ErrorCode::SUCCESS;
    if (progress.range(minimum, maximum) != OK || minimum != 0 ||
        maximum != 100 || progress.value(value) != OK || value != 0) {
        return 1;
    }
    if (progress.set_range(20, 80) != OK ||
        progress.range(minimum, maximum) != OK || minimum != 20 ||
        maximum != 80 || progress.value(value) != OK || value != 20) {
        return 2;
    }
    if (progress.set_value(50) != OK || progress.value(value) != OK ||
        value != 50) {
        return 3;
    }
    if (progress.set_value(200) != OK || progress.value(value) != OK ||
        value != 80 || progress.set_value(0) != OK ||
        progress.value(value) != OK || value != 20) {
        return 4;
    }
    if (progress.set_range(80, 20) != ErrorCode::INVALID_ARGUMENT ||
        progress.range(minimum, maximum) != OK || minimum != 20 ||
        maximum != 80 || progress.value(value) != OK || value != 20) {
        return 5;
    }
    return 0;
}
