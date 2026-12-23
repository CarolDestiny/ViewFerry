// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/toggle_switch.hpp>

int main() {
    view_ferry::ToggleSwitch value;
    return value.observation_type()[0] == 't' ? 0 : 1;
}
