// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/check_box.hpp>

int main() {
    view_ferry::CheckBox value;
    return value.observation_type()[0] == 'c' ? 0 : 1;
}
