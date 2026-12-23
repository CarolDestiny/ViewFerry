// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/radio_button.hpp>

int main() {
    view_ferry::RadioButton value;
    return value.observation_type()[0] == 'r' ? 0 : 1;
}
