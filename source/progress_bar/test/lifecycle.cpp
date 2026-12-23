// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>

int main() {
    using namespace view_ferry;
    ProgressBar progress;
    MainWindows window;
    constexpr auto OK = ErrorCode::SUCCESS;
    if (window.construct() != OK || window.attach(progress) != OK ||
        progress.set_range(10, 90) != OK || progress.set_value(50) != OK) {
        return 1;
    }
    unsigned int minimum = 0;
    unsigned int maximum = 0;
    unsigned int value = 0;
    if (progress.range(minimum, maximum) != OK || minimum != 10 ||
        maximum != 90 || progress.value(value) != OK || value != 50) {
        return 2;
    }
    if (window.detach(progress) != OK || window.destruct() != OK) {
        return 3;
    }
    return 0;
}
