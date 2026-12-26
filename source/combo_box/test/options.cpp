// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <vector>
#include <view_ferry/combo_box.hpp>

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
    constexpr auto NO_SELECTION = ComboBox::NO_SELECTION;

    ModelItem item(const std::string& key, const std::string& text,
                   bool enabled = true) {
        ModelItem value;
        value.key = key;
        value.text = text;
        value.enabled = enabled;
        return value;
    }

    bool equals(const ModelItem& a, const ModelItem& b) {
        return a.key == b.key && a.text == b.text && a.enabled == b.enabled;
    }

    bool has_options(const ComboBox& box,
                     const std::vector<ModelItem>& expected) {
        std::vector<ModelItem> actual;
        if (box.options(actual) != OK || actual.size() != expected.size()) {
            return false;
        }
        for (std::size_t i = 0; i < expected.size(); ++i) {
            if (!equals(actual[i], expected[i])) {
                return false;
            }
        }
        return true;
    }

    bool has_value(const ComboBox& box, std::size_t index,
                   const std::string& value) {
        std::size_t actual_index = 0;
        std::string text;
        return box.current_index(actual_index) == OK && actual_index == index &&
               box.text(text) == OK && text == value;
    }

    bool has_selected(const ComboBox& box, const ModelItem& expected) {
        ModelItem actual;
        return box.selected_item(actual) == OK && equals(actual, expected);
    }
}  // namespace

int main() {
    ComboBox combo;
    const auto first = item("first", "Same");
    const auto second = item("\xe4\xba\x8c", "Same");
    const auto third = item("third", "Other");
    const auto blocked = item("blocked", "Same", false);
    ModelItem selected = item("sentinel", "unchanged", false);

    VF_CHECK(has_options(combo, {}));
    VF_CHECK(combo.selected_item(selected) == ErrorCode::INVALID_STATE &&
             equals(selected, item("sentinel", "unchanged", false)));
    VF_CHECK(combo.set_options({first, second, blocked, third}) == OK);
    VF_CHECK(has_options(combo, {first, second, blocked, third}));
    VF_CHECK(combo.set_current_index(1) == OK && has_selected(combo, second));
    VF_CHECK(combo.set_current_index(2) == ErrorCode::INVALID_ARGUMENT &&
             has_value(combo, 1, "Same") && has_selected(combo, second));

    const auto renamed_second = item(second.key, "Renamed");
    const auto updated =
        std::vector<ModelItem>{blocked, renamed_second, third, first};
    VF_CHECK(combo.set_options(updated) == OK &&
             has_value(combo, 1, "Renamed") &&
             has_selected(combo, renamed_second));
    VF_CHECK(combo.set_options({third, first, blocked, renamed_second}) == OK &&
             has_value(combo, 3, "Renamed"));
    const std::vector<ModelItem> retained = {third, first, blocked,
                                             renamed_second};
    for (const auto& invalid :
         {std::vector<ModelItem>{first, first},
          std::vector<ModelItem>{item("", "Empty key")},
          std::vector<ModelItem>{item(std::string("a\0b", 3), "NUL key")},
          std::vector<ModelItem>{item("\xff", "Invalid key")},
          std::vector<ModelItem>{item("key", std::string("a\0b", 3))},
          std::vector<ModelItem>{item("key", "\xff")}}) {
        VF_CHECK(combo.set_options(invalid) == ErrorCode::INVALID_ARGUMENT &&
                 has_options(combo, retained) &&
                 has_value(combo, 3, "Renamed") &&
                 has_selected(combo, renamed_second));
    }

    VF_CHECK(combo.set_editable(true) == OK);
    VF_CHECK(combo.set_options(
                 {item(second.key, "Disabled now", false), first}) == OK &&
             has_value(combo, NO_SELECTION, ""));
    VF_CHECK(combo.set_current_index(1) == OK);
    VF_CHECK(combo.set_options({blocked, third}) == OK &&
             has_value(combo, NO_SELECTION, ""));
    VF_CHECK(combo.set_text("Same") == OK &&
             has_value(combo, NO_SELECTION, "Same"));
    VF_CHECK(combo.set_options({blocked, first, second}) == OK &&
             has_value(combo, NO_SELECTION, "Same"));
    VF_CHECK(combo.set_text("Same") == OK && has_value(combo, 1, "Same") &&
             has_selected(combo, first));

    VF_CHECK(combo.set_items({"Legacy", "Legacy"}) == OK &&
             has_options(combo, {item("", "Legacy"), item("", "Legacy")}) &&
             has_value(combo, 1, "Legacy") &&
             has_selected(combo, item("", "Legacy")));
    std::vector<std::string> labels;
    VF_CHECK(combo.items(labels) == OK &&
             labels == (std::vector<std::string>{"Legacy", "Legacy"}));
    VF_CHECK(combo.set_items({"Legacy"}) == OK &&
             has_value(combo, 0, "Legacy"));
    VF_CHECK(combo.set_options({first}) == OK &&
             has_value(combo, NO_SELECTION, ""));
    VF_CHECK(combo.set_options({}) == OK && has_options(combo, {}));
    VF_CHECK(combo.set_items({}) == OK && has_options(combo, {}));
    VF_CHECK(combo.set_items({"Legacy"}) == OK &&
             combo.set_current_index(0) == OK && combo.set_items({}) == OK &&
             has_value(combo, NO_SELECTION, "Legacy"));
    const std::string legacy_nul("a\0b", 3);
    VF_CHECK(combo.set_items({legacy_nul}) == OK &&
             has_options(combo, {item("", legacy_nul)}));
    return 0;
}
