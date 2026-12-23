// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/scroll_view.hpp>

int main() {
    view_ferry::ScrollView view;
    return view.observation_type()[0] == '\0';
}
