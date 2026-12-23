// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    MainWindows window;
    ComboBox combo;
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(combo) == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(combo.set_items({"Alpha", "Beta"}) == ErrorCode::SUCCESS);
    VF_CHECK(combo.set_current_index(1) == ErrorCode::SUCCESS);
    std::size_t index = ComboBox::NO_SELECTION;
    std::string text;
    VF_CHECK(combo.current_index(index) == ErrorCode::SUCCESS && index == 1 &&
             combo.text(text) == ErrorCode::SUCCESS && text == "Beta");
    VF_CHECK(window.detach(combo) == ErrorCode::SUCCESS);
    VF_CHECK(combo.current_index(index) == ErrorCode::SUCCESS && index == 1);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
