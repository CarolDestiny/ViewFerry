// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/combo_box.hpp>

int main() {
    view_ferry::ComboBox combo;
    return combo.observation_type() == nullptr ? 1 : 0;
}
