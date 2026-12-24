// SPDX-License-Identifier: Apache-2.0

#include <vector>
#include <view_ferry/item_model.hpp>
#include <view_ferry/list_view.hpp>

namespace {
    using namespace view_ferry;

    struct SelectionProbe final : ListView {
        unsigned calls = 0;
        std::size_t reported = NO_SELECTION;
        bool coherent = true;

        void on_selection_changed(std::size_t index) noexcept override {
            std::size_t current = NO_SELECTION;
            coherent = coherent &&
                       current_index(current) == ErrorCode::SUCCESS &&
                       current == index;
            reported = index;
            ++calls;
        }
    };
}  // namespace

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
    SelectionProbe list;
    ControlSize desired = {};
    if (list.set_size({720, 640}) != ErrorCode::SUCCESS ||
        list.measure(200, desired) != ErrorCode::SUCCESS ||
        desired.width != 200 || desired.height != 112) {
        return 19;
    }
    if (list.set_model(&model) != ErrorCode::SUCCESS) {
        return 3;
    }
    std::size_t count = 0;
    if (list.item_count(count) != ErrorCode::SUCCESS || count != 2) {
        return 4;
    }
    if (list.set_current_index(1) != ErrorCode::SUCCESS || list.reported != 1 ||
        list.calls != 1) {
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
        list.reported != 2 || list.calls != 2 ||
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
        revision != change.revision || list.calls != 2) {
        return 11;
    }
    second.enabled = false;
    if (model.update(2, second, change) != ErrorCode::SUCCESS ||
        list.selected_item(selected) != ErrorCode::INVALID_STATE ||
        list.reported != ListView::NO_SELECTION || list.calls != 3) {
        return 12;
    }
    if (list.set_current_index(1) != ErrorCode::SUCCESS ||
        model.remove(1, change) != ErrorCode::SUCCESS ||
        list.current_index(current) != ErrorCode::SUCCESS ||
        current != ListView::NO_SELECTION || list.calls != 5 ||
        list.reported != ListView::NO_SELECTION || !list.coherent) {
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
    second.enabled = true;
    if (list.set_model(&model) != ErrorCode::SUCCESS ||
        list.set_current_index(0) != ErrorCode::SUCCESS || list.calls != 6 ||
        model.remove(0, change) != ErrorCode::SUCCESS ||
        model.insert(0, second, change) != ErrorCode::SUCCESS) {
        return 17;
    }
    // The new row has a different key, even though its index is unchanged.
    if (list.set_current_index(0) != ErrorCode::SUCCESS || list.calls != 7 ||
        list.reported != 0 || !list.coherent ||
        list.selected_item(selected) != ErrorCode::SUCCESS ||
        selected.key != "two") {
        return 18;
    }
    return 0;
}
