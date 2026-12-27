// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/observation_transport.hpp>
#include <view_ferry/observation_view.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/radio_button.hpp>
#include <view_ferry/separator.hpp>
#include <view_ferry/shared_control.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/status_bar.hpp>
#include <view_ferry/text_edit.hpp>
#include <view_ferry/toggle_switch.hpp>
#include <view_ferry/toolbar.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr const char* FORM_TYPES[] = {
        "text_edit", "status_bar", "toggle_switch", "radio_button", "separator",
        "slider",    "panel",      "toolbar",       "combo_box",
    };
    constexpr std::size_t FORM_COUNT =
        sizeof(FORM_TYPES) / sizeof(FORM_TYPES[0]);
    constexpr char FILE_VALUE[] = "private-file-value";
    constexpr char MENU_VALUE[] = "private-menu-value";
    constexpr char COMBO_OPTION[] = "private-option-value";
    constexpr char HIDDEN_TEXT[] = "private-edit-value";

    class UnsharedControl final : public SharedControl {
    public:
        explicit UnsharedControl(const char* type) noexcept : type_(type) {}
        using SharedControl::set_field;

    private:
        const char* on_observation_type() const noexcept override {
            return type_;
        }
        void on_draw_shared(const ControlDrawEvent&,
                            const SharedFields&) noexcept override {}

        const char* type_;
    };

    class ClickRecorder final : public ObservationClickHandler {
    public:
        void on_click(const ObservationClick&) noexcept override { ++clicks; }
        std::atomic<unsigned> clicks{0};
    };

    struct Form {
        TextEdit edit;
        StatusBar status;
        ToggleSwitch toggle;
        RadioButton radio;
        Separator separator;
        Slider slider;
        ComboBox combo;
        Toolbar toolbar;
        Panel panel;
        UnsharedControl menu{"menu"};
        UnsharedControl file{"private_file"};
        MainWindows window;
    };

    LayoutConstraints bounds(int x, int y, int width, int height) noexcept {
        LayoutConstraints result;
        result.left = layout_pixels(static_cast<float>(x));
        result.top = layout_pixels(static_cast<float>(y));
        result.width = layout_pixels(static_cast<float>(width));
        result.height = layout_pixels(static_cast<float>(height));
        return result;
    }

    bool prepare_form(Form& form) {
        VF_CHECK(
            form.edit.set_text("Initial form text") == OK &&
            form.status.set_text("Ready") == OK &&
            form.status.set_progress(37) == OK &&
            form.status.set_progress_visible(true) == OK &&
            form.toggle.set_checked(true) == OK && form.toggle.hide() == OK &&
            form.radio.set_text("Primary") == OK &&
            form.radio.set_checked(true) == OK &&
            form.separator.set_orientation(SeparatorOrientation::VERTICAL) ==
                OK &&
            form.slider.set_range(-80, -10) == OK &&
            form.slider.set_step(7) == OK && form.slider.set_value(-25) == OK &&
            form.slider.set_orientation(SliderOrientation::VERTICAL) == OK &&
            form.combo.set_items({COMBO_OPTION, "other option"}) == OK &&
            form.combo.set_editable(true) == OK &&
            form.combo.set_text("Authorized combo text") == OK &&
            form.menu.set_field("caption", MENU_VALUE) == OK &&
            form.file.set_field("path", FILE_VALUE) == OK);
        VF_CHECK(
            form.panel.add_child(form.edit, bounds(12, 14, 240, 30)) == OK &&
            form.panel.add_child(form.status, bounds(12, 52, 240, 30)) == OK &&
            form.panel.add_child(form.toggle, bounds(12, 92, 86, 28)) == OK &&
            form.panel.add_child(form.radio, bounds(116, 92, 100, 28)) == OK &&
            form.panel.add_child(form.separator, bounds(270, 14, 2, 150)) ==
                OK &&
            form.panel.add_child(form.slider, bounds(300, 14, 36, 150)) == OK &&
            form.panel.add_child(form.toolbar, bounds(12, 140, 240, 44)) ==
                OK &&
            form.toolbar.add_item(form.combo, bounds(4, 5, 202, 32)) == OK &&
            form.panel.set_position({18, 20}) == OK &&
            form.panel.set_size({365, 230}) == OK &&
            form.window.construct() == OK &&
            form.window.attach(form.panel) == OK &&
            form.window.attach(form.menu) == OK &&
            form.window.attach(form.file) == OK);
        return true;
    }

    const ObservationControl* find(const ObservationSnapshot& snapshot,
                                   const char* type) noexcept {
        for (const auto& control : snapshot.controls) {
            if (control.type == type) {
                return &control;
            }
        }
        return nullptr;
    }

    const std::string* property(const ObservationControl& control,
                                const char* name) noexcept {
        for (const auto& entry : control.properties) {
            if (entry.name == name) {
                return &entry.value;
            }
        }
        return nullptr;
    }

    struct Expected {
        const char* name;
        const char* value;
    };

    bool has(const ObservationSnapshot& snapshot, const char* type,
             std::initializer_list<Expected> expected) {
        const auto* control = find(snapshot, type);
        if (!control) {
            std::fprintf(stderr, "Missing control type %s\n", type);
            return false;
        }
        for (const auto& entry : expected) {
            const auto* actual = property(*control, entry.name);
            if (!actual || *actual != entry.value) {
                std::fprintf(stderr, "%s.%s expected '%s', got '%s'\n", type,
                             entry.name, entry.value,
                             actual ? actual->c_str() : "(missing)");
                return false;
            }
        }
        return true;
    }

    bool public_snapshot(MainWindows& host,
                         const ObservationSessionAccessPolicy& policy,
                         ObservationSnapshot& result) {
        ObservationTransportBatch batch;
        ObservationSessionDecisionResult decision;
        VF_CHECK(host.observation_prepare({}, policy, batch, decision) == OK &&
                 decision.decision == ObservationSessionDecision::SNAPSHOT &&
                 batch.frames.size() == 1);
        const auto& frame = batch.frames.front();
        return observation_wire_decode_snapshot(frame.data(), frame.size(),
                                                result) == OK;
    }

    bool private_values_absent(const ObservationSnapshot& snapshot) {
        VF_CHECK(!find(snapshot, "menu") && !find(snapshot, "private_file"));
        for (const auto& control : snapshot.controls) {
            for (const auto& entry : control.properties) {
                VF_CHECK(
                    entry.value != MENU_VALUE && entry.value != FILE_VALUE &&
                    entry.value != COMBO_OPTION && entry.value != HIDDEN_TEXT);
            }
        }
        return true;
    }

    bool read_only(const ObservationSnapshot& snapshot) {
        for (const auto* type : {"text_edit", "toggle_switch", "radio_button",
                                 "slider", "combo_box"}) {
            VF_CHECK(has(snapshot, type, {{"enabled", "false"}}));
        }
        return true;
    }

    bool check_tree(const ObservationSnapshot& snapshot) {
        VF_CHECK(snapshot.controls.size() == FORM_COUNT);
        for (const auto* type : FORM_TYPES) {
            VF_CHECK(find(snapshot, type));
        }
        const auto* panel = find(snapshot, "panel");
        const auto* toolbar = find(snapshot, "toolbar");
        VF_CHECK(panel->parent == OBSERVATION_ROOT &&
                 toolbar->parent == panel->identity &&
                 find(snapshot, "combo_box")->parent == toolbar->identity);
        for (const auto* type : {"text_edit", "status_bar", "toggle_switch",
                                 "radio_button", "separator", "slider"}) {
            VF_CHECK(find(snapshot, type)->parent == panel->identity);
        }
        VF_CHECK(has(snapshot, "panel",
                     {{"x", "18"}, {"y", "20"}, {"width", "365"}}) &&
                 has(snapshot, "toolbar",
                     {{"x", "12"}, {"y", "140"}, {"height", "44"}}) &&
                 has(snapshot, "combo_box",
                     {{"x", "4"}, {"y", "5"}, {"width", "202"}}));
        return true;
    }

    using Ids = std::array<ObservationIdentity, FORM_COUNT>;

    bool identities_match(const ObservationSnapshot& snapshot, const Ids& ids) {
        for (std::size_t i = 0; i < FORM_COUNT; ++i) {
            const auto* control = find(snapshot, FORM_TYPES[i]);
            VF_CHECK(control && ids[i] == control->identity);
        }
        return true;
    }

    bool initial_values(const ObservationSnapshot& snapshot) {
        VF_CHECK(
            has(snapshot, "text_edit", {{"text", "Initial form text"}}) &&
            has(snapshot, "status_bar",
                {{"text", "Ready"},
                 {"progress", "37"},
                 {"progress_visible", "true"}}) &&
            has(snapshot, "toggle_switch",
                {{"checked", "true"}, {"visible", "false"}}) &&
            has(snapshot, "radio_button",
                {{"text", "Primary"}, {"checked", "true"}}) &&
            has(snapshot, "separator", {{"orientation", "vertical"}}) &&
            has(snapshot, "slider",
                {{"minimum", "-80"},
                 {"maximum", "-10"},
                 {"value", "-25"},
                 {"step", "7"},
                 {"orientation", "vertical"}}) &&
            has(snapshot, "combo_box",
                {{"text", "Authorized combo text"}, {"editable", "true"}}));
        return true;
    }

    bool replay_delta(Form& form, const ObservationSnapshot& baseline,
                      ObservationView& viewer, const Ids& ids) {
        ObservationReplica replica;
        VF_CHECK(replica.apply_snapshot(baseline) == OK &&
                 form.slider.set_range(-140, -90) == OK &&
                 form.slider.set_value(-123) == OK &&
                 form.status.set_text("Warmed up") == OK &&
                 form.status.set_progress_visible(false) == OK &&
                 form.combo.set_text("Read-only preview") == OK &&
                 form.combo.set_editable(false) == OK &&
                 form.toggle.show() == OK);
        const auto slider = find(baseline, "slider")->identity;
        std::vector<ObservationChange> changes;
        VF_CHECK(form.window.observation_changes(baseline.revision, changes) ==
                 OK);
        bool minimum_changed = false;
        bool maximum_changed = false;
        ObservationSnapshot state, rendered;
        for (const auto& change : changes) {
            VF_CHECK(replica.apply_change(change) == OK &&
                     replica.snapshot(state) == OK &&
                     viewer.apply(state) == OK &&
                     viewer.rendered_snapshot(rendered) == OK &&
                     identities_match(rendered, ids) && read_only(rendered));
            if (change.identity == slider) {
                minimum_changed |= change.property_name == "minimum";
                maximum_changed |= change.property_name == "maximum";
                const auto* source = find(state, "slider");
                VF_CHECK(source);
                const auto* minimum = property(*source, "minimum");
                const auto* maximum = property(*source, "maximum");
                const auto* value = property(*source, "value");
                VF_CHECK(minimum && maximum && value &&
                         has(rendered, "slider",
                             {{"minimum", minimum->c_str()},
                              {"maximum", maximum->c_str()},
                              {"value", value->c_str()}}));
            }
        }
        VF_CHECK(
            minimum_changed && maximum_changed &&
            has(rendered, "slider",
                {{"minimum", "-140"}, {"maximum", "-90"}, {"value", "-123"}}) &&
            has(rendered, "status_bar",
                {{"text", "Warmed up"}, {"progress_visible", "false"}}) &&
            has(rendered, "combo_box",
                {{"text", "Read-only preview"}, {"editable", "false"}}) &&
            has(rendered, "toggle_switch", {{"visible", "true"}}) &&
            check_tree(rendered));
        return true;
    }

    bool use_defaults(Form& form, ObservationSessionAccessPolicy policy,
                      ObservationView& viewer, const Ids& ids) {
        VF_CHECK(form.edit.set_text(HIDDEN_TEXT) == OK);
        policy.hidden_properties = {
            "text",     "checked",          "editable",
            "progress", "progress_visible", "orientation",
            "minimum",  "maximum",          "step",
            "value"};
        ObservationSnapshot redacted;
        VF_CHECK(public_snapshot(form.window, policy, redacted) &&
                 private_values_absent(redacted) && check_tree(redacted) &&
                 !property(*find(redacted, "text_edit"), "text") &&
                 !property(*find(redacted, "slider"), "minimum") &&
                 viewer.apply(redacted) == OK);
        ObservationSnapshot restored;
        VF_CHECK(
            viewer.rendered_snapshot(restored) == OK &&
            private_values_absent(restored) &&
            identities_match(restored, ids) && read_only(restored) &&
            check_tree(restored) &&
            has(restored, "text_edit", {{"text", ""}}) &&
            has(restored, "status_bar",
                {{"text", ""},
                 {"progress", "0"},
                 {"progress_visible", "false"}}) &&
            has(restored, "toggle_switch", {{"checked", "false"}}) &&
            has(restored, "radio_button",
                {{"text", ""}, {"checked", "false"}}) &&
            has(restored, "separator", {{"orientation", "horizontal"}}) &&
            has(restored, "slider",
                {{"minimum", "0"},
                 {"maximum", "100"},
                 {"value", "0"},
                 {"step", "1"},
                 {"orientation", "horizontal"}}) &&
            has(restored, "combo_box", {{"text", ""}, {"editable", "false"}}));
        return true;
    }

    bool exercise() {
        Form form;
        ClickRecorder recorder;
        ObservationView viewer;
        VF_CHECK(prepare_form(form));
        ObservationSnapshot local;
        VF_CHECK(form.window.observation_snapshot(local) == OK &&
                 find(local, "menu") && find(local, "private_file") &&
                 has(local, "menu", {{"data.caption", MENU_VALUE}}) &&
                 has(local, "private_file", {{"data.path", FILE_VALUE}}));
        ObservationSessionAccessPolicy policy;
        policy.sharing_enabled = true;
        for (const auto* type : FORM_TYPES) {
            const auto* control = find(local, type);
            VF_CHECK(control);
            policy.visible_controls.push_back(control->identity);
        }
        ObservationSnapshot initial, rendered;
        VF_CHECK(public_snapshot(form.window, policy, initial) &&
                 private_values_absent(initial) && check_tree(initial) &&
                 initial_values(initial) &&
                 viewer.construct_interactive(recorder) == OK &&
                 viewer.apply(initial) == OK &&
                 viewer.placeholder_count() == 0 &&
                 viewer.rendered_snapshot(rendered) == OK &&
                 check_tree(rendered) && initial_values(rendered) &&
                 read_only(rendered) && private_values_absent(rendered));
        Ids identities = {};
        for (std::size_t i = 0; i < FORM_COUNT; ++i) {
            const auto* type = FORM_TYPES[i];
            identities[i] = find(rendered, type)->identity;
            VF_CHECK(viewer.apply_interactive(
                         initial, {find(initial, type)->identity}) ==
                     ErrorCode::INVALID_ARGUMENT);
        }
        VF_CHECK(viewer.rendered_snapshot(rendered) == OK &&
                 identities_match(rendered, identities) &&
                 replay_delta(form, initial, viewer, identities) &&
                 use_defaults(form, policy, viewer, identities) &&
                 recorder.clicks == 0);
        VF_CHECK(form.window.destruct() == OK);
        return true;
    }
}  // namespace

int main() { return exercise() ? 0 : 1; }
