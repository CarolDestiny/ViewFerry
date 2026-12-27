// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <initializer_list>
#include <view_ferry/observation_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

#if defined(_WIN32) || defined(VIEW_FERRY_X11)
using view_ferry::ObservationControl;
using view_ferry::ObservationIdentity;
using view_ferry::ObservationProperty;
using view_ferry::ObservationSnapshot;

namespace {
    ObservationControl node(
        ObservationIdentity identity, ObservationIdentity parent,
        const char* type,
        std::initializer_list<ObservationProperty> properties) {
        ObservationControl control;
        control.identity = identity;
        control.parent = parent;
        control.type = type;
        control.properties = properties;
        return control;
    }

    std::string property(const ObservationControl& control, const char* name) {
        for (const auto& entry : control.properties) {
            if (entry.name == name) {
                return entry.value;
            }
        }
        return {};
    }

    ObservationControl find(const ObservationSnapshot& snapshot,
                            const char* type) {
        for (const auto& control : snapshot.controls) {
            if (control.type == type) {
                return control;
            }
        }
        return {};
    }
}  // namespace
#endif

int main() {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    ObservationView viewer;
    VF_CHECK(!viewer.is_open());
    ObservationSnapshot source;
    VF_CHECK(viewer.apply(source) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(viewer.show() == ErrorCode::NOT_CONSTRUCTED);
    std::vector<std::string> capabilities;
    VF_CHECK(ObservationView::capabilities(capabilities) == OK);
    const std::vector<std::string> expected = {
        "label",      "progress_bar",  "button",       "check_box", "text_edit",
        "combo_box",  "toggle_switch", "radio_button", "slider",    "separator",
        "status_bar", "panel",         "toolbar"};
    VF_CHECK(capabilities == expected);
#if !defined(_WIN32) && !defined(VIEW_FERRY_X11)
    VF_CHECK(viewer.construct() == ErrorCode::WINDOW_CREATION_FAILED);
    return 0;
#else
    VF_CHECK(viewer.construct() == OK);
    VF_CHECK(viewer.construct() == ErrorCode::ALREADY_CONSTRUCTED);
    VF_CHECK(viewer.is_open());

    source.window = 25;
    source.revision = 10;
    source.controls = {
        node(3, 2, "progress_bar",
             {{"x", "-2"},
              {"y", "40"},
              {"width", "120"},
              {"height", "18"},
              {"minimum", "20"},
              {"maximum", "60"},
              {"value", "31"}}),
        node(2, OBSERVATION_ROOT, "custom_panel",
             {{"x", "8"},
              {"y", "12"},
              {"width", "240"},
              {"height", "100"},
              {"text", "private custom data"},
              {"style", "title"}}),
        node(4, OBSERVATION_ROOT, "button",
             {{"text", "Read only"},
              {"y", "200"},
              {"width", "120"},
              {"height", "30"},
              {"enabled", "true"},
              {"visible", "false"}}),
        node(5, OBSERVATION_ROOT, "check_box",
             {{"text", "Enabled on host"},
              {"x", "2147483648"},
              {"y", "240"},
              {"width", "160"},
              {"height", "26"},
              {"checked", "true"}}),
    };

    VF_CHECK(viewer.apply(source) == OK);
    VF_CHECK(viewer.placeholder_count() == 1);
    ObservationSnapshot rendered;
    VF_CHECK(viewer.rendered_snapshot(rendered) == OK);
    VF_CHECK(rendered.controls.size() == 4);
    const auto placeholder = find(rendered, "label");
    const auto initial_progress = find(rendered, "progress_bar");
    const auto button = find(rendered, "button");
    const auto box = find(rendered, "check_box");
    VF_CHECK(property(placeholder, "text") ==
             "Unsupported control (custom_panel)");
    VF_CHECK(placeholder.parent == OBSERVATION_ROOT);
    VF_CHECK(property(placeholder, "style").empty());
    VF_CHECK(initial_progress.parent == placeholder.identity);
    VF_CHECK(property(initial_progress, "x") == "-2");
    VF_CHECK(property(initial_progress, "width") == "120");
    VF_CHECK(property(initial_progress, "value") == "31");
    VF_CHECK(property(button, "text") == "Read only");
    VF_CHECK(property(button, "enabled") == "false");
    VF_CHECK(property(button, "visible") == "false");
    VF_CHECK(property(box, "checked") == "true");
    VF_CHECK(property(box, "enabled") == "false");
    VF_CHECK(property(box, "x") == "0");

    auto invalid = source;
    invalid.controls[1].parent = 3;
    VF_CHECK(viewer.apply(invalid) == ErrorCode::INVALID_ARGUMENT);
    invalid.controls[1].parent = 123;
    VF_CHECK(viewer.apply(invalid) == ErrorCode::INVALID_ARGUMENT);
    invalid.controls[1].parent = OBSERVATION_ROOT;
    invalid.controls[1].identity = 3;
    VF_CHECK(viewer.apply(invalid) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(viewer.rendered_snapshot(rendered) == OK);
    VF_CHECK(find(rendered, "progress_bar").identity ==
             initial_progress.identity);

    source.revision += 1;
    source.controls[0].properties[6].value = "46";
    VF_CHECK(viewer.apply(source) == OK);
    VF_CHECK(viewer.rendered_snapshot(rendered) == OK);
    auto progress = find(rendered, "progress_bar");
    VF_CHECK(progress.identity == initial_progress.identity);
    VF_CHECK(property(progress, "value") == "46");
    const auto applied_revision = rendered.revision;
    VF_CHECK(viewer.apply(source) == OK);
    VF_CHECK(viewer.rendered_snapshot(rendered) == OK);
    VF_CHECK(rendered.revision == applied_revision);

    // A range transition can have temporarily inconsistent endpoints.
    source.revision += 1;
    source.controls[0].properties[4].value = "60";
    VF_CHECK(viewer.apply(source) == OK);
    source.revision += 1;
    source.controls[0].properties[5].value = "90";
    VF_CHECK(viewer.apply(source) == OK);
    VF_CHECK(viewer.rendered_snapshot(rendered) == OK);
    progress = find(rendered, "progress_bar");
    VF_CHECK(progress.identity == initial_progress.identity);
    VF_CHECK(property(progress, "minimum") == "60");
    VF_CHECK(property(progress, "maximum") == "90");
    VF_CHECK(property(progress, "value") == "60");

    // Changing the parent's type rebuilds its subtree with the new parent.
    source.revision += 1;
    source.controls[1].type = "label";
    source.controls[1].properties[4].value = "Group";
    VF_CHECK(viewer.apply(source) == OK);
    VF_CHECK(viewer.placeholder_count() == 0);
    VF_CHECK(viewer.rendered_snapshot(rendered) == OK);
    progress = find(rendered, "progress_bar");
    const auto parent = find(rendered, "label");
    VF_CHECK(progress.parent == parent.identity);
    VF_CHECK(progress.identity != initial_progress.identity);
    VF_CHECK(parent.identity != placeholder.identity);
    VF_CHECK(find(rendered, "button").identity == button.identity);

    VF_CHECK(property(parent, "style") == "title");
    const auto check_style = [&](const char* expected) {
        if (viewer.rendered_snapshot(rendered) != OK) {
            return false;
        }
        const auto label = find(rendered, "label");
        return label.identity == parent.identity &&
               property(label, "style") == expected;
    };
    auto& style = source.controls[1].properties.back().value;
    for (const char* next : {"heading", "muted", "body"}) {
        source.revision += 1;
        style = next;
        VF_CHECK(viewer.apply(source) == OK && check_style(next));
        const auto revision = rendered.revision;
        VF_CHECK(viewer.apply(source) == OK && check_style(next));
        VF_CHECK(rendered.revision == revision);
    }

    source.revision += 1;
    style = "title";
    VF_CHECK(viewer.apply(source) == OK && check_style("title"));
    source.revision += 1;
    style = "future-style";
    VF_CHECK(viewer.apply(source) == OK && check_style("body"));

    source.revision += 1;
    style = "muted";
    VF_CHECK(viewer.apply(source) == OK && check_style("muted"));
    source.revision += 1;
    source.controls[1].properties.pop_back();
    VF_CHECK(viewer.apply(source) == OK && check_style("body"));

    // A different source window may reuse IDs and revision numbers.
    source.window += 1;
    source.revision = 0;
    VF_CHECK(viewer.apply(source) == OK);
    VF_CHECK(viewer.rendered_snapshot(rendered) == OK);
    VF_CHECK(find(rendered, "button").identity != button.identity);

    source.controls.clear();
    VF_CHECK(viewer.apply(source) == OK);
    VF_CHECK(viewer.rendered_snapshot(rendered) == OK &&
             rendered.controls.empty());

    // Leave a tree attached to exercise teardown by the viewer destructor.
    source.controls = {
        node(8, OBSERVATION_ROOT, "label",
             {{"width", "80"}, {"height", "20"}, {"text", "End"}}),
        node(9, 8, "check_box", {})};
    VF_CHECK(viewer.apply(source) == OK);
    return 0;
#endif
}
