// SPDX-License-Identifier: Apache-2.0

#include <string>
#include <vector>
#include <view_ferry/combo_box.hpp>

int main() {
    using namespace view_ferry;
    ComboBox combo;
    std::size_t index = 0;
    bool editable = true;
    std::string text = "unchanged";
    std::vector<std::string> values = {"One", "二", "Three"};
    if (combo.current_index(index) != ErrorCode::SUCCESS ||
        index != ComboBox::NO_SELECTION ||
        combo.set_items(values) != ErrorCode::SUCCESS ||
        combo.current_index(index) != ErrorCode::SUCCESS ||
        index != ComboBox::NO_SELECTION ||
        combo.set_current_index(1) != ErrorCode::SUCCESS ||
        combo.current_index(index) != ErrorCode::SUCCESS || index != 1 ||
        combo.text(text) != ErrorCode::SUCCESS || text != "二") {
        return 1;
    }
    if (combo.set_current_index(9) != ErrorCode::INVALID_ARGUMENT ||
        combo.set_items(std::vector<std::string>{"bad\xFF"}) !=
            ErrorCode::INVALID_ARGUMENT ||
        combo.set_editable(true) != ErrorCode::SUCCESS ||
        combo.is_editable(editable) != ErrorCode::SUCCESS || !editable ||
        combo.set_text("custom") != ErrorCode::SUCCESS ||
        combo.current_index(index) != ErrorCode::SUCCESS ||
        index != ComboBox::NO_SELECTION ||
        combo.text(text) != ErrorCode::SUCCESS || text != "custom") {
        return 2;
    }
    if (combo.set_items({"Alpha", "Alpha"}) != ErrorCode::SUCCESS ||
        combo.text(text) != ErrorCode::SUCCESS || text != "custom" ||
        combo.set_text("invalid\xff") != ErrorCode::INVALID_ARGUMENT ||
        combo.text(text) != ErrorCode::SUCCESS || text != "custom" ||
        combo.set_text("Alpha") != ErrorCode::SUCCESS ||
        combo.current_index(index) != ErrorCode::SUCCESS || index != 0 ||
        combo.set_current_index(ComboBox::NO_SELECTION) != ErrorCode::SUCCESS ||
        combo.text(text) != ErrorCode::SUCCESS || !text.empty()) {
        return 3;
    }
    if (combo.set_editable(false) != ErrorCode::SUCCESS ||
        combo.set_text("blocked") != ErrorCode::INVALID_STATE) {
        return 4;
    }
    return 0;
}
