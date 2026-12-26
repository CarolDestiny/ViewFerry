// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <thread>
#include <view_ferry/combo_box_binding.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    ModelItem option(const char* key, const char* text, bool enabled = true) {
        ModelItem item;
        item.key = key;
        item.text = text;
        item.enabled = enabled;
        return item;
    }

    struct Mirror final : ComboBox {
        unsigned edits = 0;
        void on_selection_edited(std::size_t) noexcept override { ++edits; }
        void on_text_edited(const std::string&) noexcept override { ++edits; }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    MutableItemModel model;
    Mirror mirror;
    ComboBoxBindingTarget target(mirror);
    ItemBinding link;
    ModelChange change;
    VF_CHECK(model.insert(0, option("a", "Mirror"), change) == OK &&
             model.insert(1, option("b", "Mirror"), change) == OK);
    VF_CHECK(link.bind(model, target) == OK &&
             mirror.set_current_index(1) == OK);

    ErrorCode result = ErrorCode::INVALID_STATE;
    std::thread writer([&] {
        result = model.insert(0, option("new", "Primary"), change);
        if (result == OK) {
            result = model.update(2, option("b", "Backup"), change);
        }
    });
    writer.join();
    std::size_t index = 0;
    ModelItem selected;
    VF_CHECK(result == OK && link.applied_revision() == 4 &&
             mirror.current_index(index) == OK && index == 2 &&
             mirror.selected_item(selected) == OK && selected.key == "b" &&
             selected.text == "Backup");

    VF_CHECK(model.update(0, option("b", "Duplicate"), change) == OK &&
             link.last_error() == ErrorCode::INVALID_ARGUMENT &&
             link.applied_revision() == 4 &&
             mirror.selected_item(selected) == OK && selected.key == "b" &&
             selected.text == "Backup");
    VF_CHECK(model.remove(0, change) == OK && link.last_error() == OK &&
             link.applied_revision() == 6 &&
             mirror.current_index(index) == OK && index == 1);
    VF_CHECK(model.update(1, option("b", "Backup", false), change) == OK &&
             mirror.current_index(index) == OK &&
             index == ComboBox::NO_SELECTION &&
             mirror.set_current_index(1) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(mirror.set_editable(true) == OK &&
             mirror.set_text("custom") == OK && model.clear(change) == OK);
    std::string text;
    std::vector<ModelItem> options;
    VF_CHECK(mirror.text(text) == OK && text == "custom" &&
             mirror.options(options) == OK && options.empty() &&
             link.applied_revision() == 8);
    VF_CHECK(link.unbind() == OK &&
             model.insert(0, option("after", "After"), change) == OK &&
             mirror.options(options) == OK && options.empty() &&
             mirror.edits == 0);
    return 0;
}
