// SPDX-License-Identifier: Apache-2.0

#include <vector>
#include <view_ferry/item_model.hpp>
#include <view_ferry/list_view.hpp>

int main() {
    using namespace view_ferry;
    MutableItemModel model;
    ModelItem first;
    first.key = "one";
    first.text = "One";
    ModelChange change;
    if (model.insert(0, first, change) != ErrorCode::SUCCESS) return 1;
    ModelItem second;
    second.key = "two";
    second.text = "Two";
    if (model.insert(1, second, change) != ErrorCode::SUCCESS) return 2;
    ListView list;
    if (list.set_model(&model) != ErrorCode::SUCCESS) return 3;
    std::size_t count = 0;
    if (list.item_count(count) != ErrorCode::SUCCESS || count != 2) return 4;
    if (list.set_current_index(1) != ErrorCode::SUCCESS) return 5;
    ModelItem selected;
    if (list.selected_item(selected) != ErrorCode::SUCCESS ||
        selected.text != "Two") return 6;
    if (list.set_current_index(9) != ErrorCode::INVALID_ARGUMENT) return 7;
    if (list.set_model(nullptr) != ErrorCode::SUCCESS) return 8;
    bool has_model = true;
    if (list.has_model(has_model) != ErrorCode::SUCCESS || has_model) return 9;
    return 0;
}
