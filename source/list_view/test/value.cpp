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
    if (model.insert(0, first, change) != ErrorCode::SUCCESS) {
        return 1;
    }
    ModelItem second;
    second.key = "two";
    second.text = "Two";
    if (model.insert(1, second, change) != ErrorCode::SUCCESS) {
        return 2;
    }
    ListView list;
    if (list.set_model(&model) != ErrorCode::SUCCESS) {
        return 3;
    }
    std::size_t count = 0;
    if (list.item_count(count) != ErrorCode::SUCCESS || count != 2) {
        return 4;
    }
    if (list.set_current_index(1) != ErrorCode::SUCCESS) {
        return 5;
    }
    ModelItem selected;
    if (list.selected_item(selected) != ErrorCode::SUCCESS ||
        selected.text != "Two") {
        return 6;
    }
    if (list.set_current_index(9) != ErrorCode::INVALID_ARGUMENT) {
        return 7;
    }
    ModelItem disabled;
    disabled.key = "disabled";
    disabled.enabled = false;
    if (model.insert(0, disabled, change) != ErrorCode::SUCCESS) {
        return 8;
    }
    std::size_t current = ListView::NO_SELECTION;
    if (list.current_index(current) != ErrorCode::SUCCESS || current != 2 ||
        list.set_current_index(0) != ErrorCode::INVALID_ARGUMENT) {
        return 9;
    }
    second.text = "Updated";
    if (model.update(2, second, change) != ErrorCode::SUCCESS) {
        return 10;
    }
    ModelRevision revision = 0;
    if (list.selected_item(selected) != ErrorCode::SUCCESS ||
        selected.text != "Updated" ||
        list.model_revision(revision) != ErrorCode::SUCCESS ||
        revision != change.revision) {
        return 11;
    }
    second.enabled = false;
    if (model.update(2, second, change) != ErrorCode::SUCCESS ||
        list.selected_item(selected) != ErrorCode::INVALID_STATE) {
        return 12;
    }
    if (list.set_current_index(1) != ErrorCode::SUCCESS ||
        model.remove(1, change) != ErrorCode::SUCCESS ||
        list.current_index(current) != ErrorCode::SUCCESS ||
        current != ListView::NO_SELECTION) {
        return 13;
    }
    if (model.clear(change) != ErrorCode::SUCCESS ||
        list.item_count(count) != ErrorCode::SUCCESS || count != 0) {
        return 14;
    }
    if (list.set_model(nullptr) != ErrorCode::SUCCESS) {
        return 15;
    }
    bool has_model = true;
    if (list.has_model(has_model) != ErrorCode::SUCCESS || has_model ||
        model.insert(0, first, change) != ErrorCode::SUCCESS ||
        list.item_count(count) != ErrorCode::SUCCESS || count != 0 ||
        list.model_revision(revision) != ErrorCode::SUCCESS || revision != 0) {
        return 16;
    }
    return 0;
}
