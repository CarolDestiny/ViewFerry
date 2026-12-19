// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <vector>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/text_edit.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    const view_ferry::ObservationProperty* find_property(
        const view_ferry::ObservationControl& control, const char* name) {
        for (const auto& property : control.properties) {
            if (property.name == name) {
                return &property;
            }
        }
        return nullptr;
    }
}

int main() {
    using namespace view_ferry;
    Button button;
    TextEdit edit;
    MainWindows window;
    ObservationSnapshot snapshot;
    std::vector<ObservationChange> changes;

    VF_CHECK(button.set_text("Save") == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_text("Draft") == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(button) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(edit) == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 16 && snapshot.controls.size() == 2 &&
             snapshot.controls[0].type == "button" &&
             snapshot.controls[1].type == "text_edit" &&
             find_property(snapshot.controls[0], "text")->value == "Save" &&
             find_property(snapshot.controls[1], "text")->value == "Draft");
    VF_CHECK(window.observation_changes(0, changes) == ErrorCode::SUCCESS &&
             changes.size() == 16 && changes[7].property_name == "text" &&
             changes[7].property_value == "Save" &&
             changes[15].property_name == "text" &&
             changes[15].property_value == "Draft");

    VF_CHECK(button.set_text("Save now") == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_text("Published") == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.revision == 18 &&
             find_property(snapshot.controls[0], "text")->value == "Save now" &&
             find_property(snapshot.controls[1], "text")->value ==
                 "Published");
    VF_CHECK(window.observation_changes(16, changes) == ErrorCode::SUCCESS &&
             changes.size() == 2 && changes[0].property_name == "text" &&
             changes[0].property_value == "Save now" &&
             changes[1].property_name == "text" &&
             changes[1].property_value == "Published");

    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
