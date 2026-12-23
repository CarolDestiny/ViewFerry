// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstddef>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct Probe final : view_ferry::Control {};

    struct CompositeProbe final : view_ferry::Control {
        view_ferry::ErrorCode add(view_ferry::Control& child) noexcept {
            return attach_child(child);
        }

        view_ferry::ErrorCode remove(view_ferry::Control& child) noexcept {
            return detach_child(child);
        }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    Probe child;
    Probe parent;
    CompositeProbe composite;
    MainWindows window;
    ObservationSnapshot snapshot;

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child, parent) == ErrorCode::INVALID_STATE);
    VF_CHECK(window.attach(composite) == ErrorCode::SUCCESS);
    VF_CHECK(composite.add(child) == ErrorCode::SUCCESS);
    Control* queried_parent = nullptr;
    std::size_t children = 0;
    VF_CHECK(child.parent(queried_parent) == ErrorCode::SUCCESS &&
             queried_parent == &composite &&
             composite.child_count(children) == ErrorCode::SUCCESS &&
             children == 1);
    VF_CHECK(composite.remove(child) == ErrorCode::SUCCESS &&
             child.parent(queried_parent) == ErrorCode::SUCCESS &&
             queried_parent == nullptr &&
             composite.child_count(children) == ErrorCode::SUCCESS &&
             children == 0);
    VF_CHECK(window.detach(composite) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child, parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    bool focused = false;
    VF_CHECK(parent.focus() == ErrorCode::SUCCESS &&
             parent.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(child.focus() == ErrorCode::SUCCESS &&
             child.is_focused(focused) == ErrorCode::SUCCESS && focused &&
             parent.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(window.observation_snapshot(snapshot) == ErrorCode::SUCCESS &&
             snapshot.controls.size() == 2 &&
             snapshot.controls[0].parent == OBSERVATION_ROOT &&
             snapshot.controls[1].parent == snapshot.controls[0].identity);
    LayoutConstraints parent_layout;
    parent_layout.left = layout_pixels(10.0f);
    parent_layout.top = layout_pixels(20.0f);
    parent_layout.width = layout_pixels(120.0f);
    parent_layout.height = layout_pixels(60.0f);
    VF_CHECK(window.set_layout(parent, parent_layout) == ErrorCode::SUCCESS);
    ControlPosition parent_position = {};
    ControlSize parent_size = {};
    VF_CHECK(parent.position(parent_position) == ErrorCode::SUCCESS &&
             parent_position.x == 10 && parent_position.y == 20 &&
             parent.size(parent_size) == ErrorCode::SUCCESS &&
             parent_size.width == 120 && parent_size.height == 60);
    LayoutConstraints child_layout;
    child_layout.right = layout_pixels(5.0f);
    child_layout.bottom = layout_pixels(5.0f);
    child_layout.width = layout_pixels(30.0f);
    child_layout.height = layout_pixels(20.0f);
    VF_CHECK(window.set_layout(child, child_layout) == ErrorCode::SUCCESS);
    VF_CHECK(window.relayout() == ErrorCode::SUCCESS);
    ControlPosition child_position = {};
    ControlSize child_size = {};
    VF_CHECK(child.position(child_position) == ErrorCode::SUCCESS &&
             child_position.x == 85 && child_position.y == 35 &&
             child.size(child_size) == ErrorCode::SUCCESS &&
             child_size.width == 30 && child_size.height == 20);
    parent_layout.width = layout_percent(50.0f);
    VF_CHECK(window.set_layout(parent, parent_layout) == ErrorCode::SUCCESS);
    VF_CHECK(parent.size(parent_size) == ErrorCode::SUCCESS);
    const auto before_resize = parent_size.width;
    VF_CHECK(window.set_size(800, 600) == ErrorCode::SUCCESS);
    VF_CHECK(parent.size(parent_size) == ErrorCode::SUCCESS &&
             parent_size.width > before_resize);
    VF_CHECK(child.position(child_position) == ErrorCode::SUCCESS &&
             child_position.x == parent_size.width - 35);
    VF_CHECK(window.clear_layout(parent) == ErrorCode::SUCCESS);
    VF_CHECK(parent.set_size({300, 40}) == ErrorCode::SUCCESS);
    child_layout.left = layout_pixels(100.0f);
    child_layout.right = layout_pixels(100.0f);
    child_layout.width = layout_auto();
    VF_CHECK(window.set_layout(child, child_layout) == ErrorCode::SUCCESS);
    VF_CHECK(child.size(child_size) == ErrorCode::SUCCESS &&
             child_size.width == 100);
    VF_CHECK(parent.set_size({150, 40}) == ErrorCode::SUCCESS);
    VF_CHECK(window.relayout() == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(child.size(child_size) == ErrorCode::SUCCESS &&
             child_size.width == 100);
    VF_CHECK(window.clear_layout(child) == ErrorCode::SUCCESS);
    VF_CHECK(window.set_size(700, 500) == ErrorCode::SUCCESS);
    VF_CHECK(parent.size(parent_size) == ErrorCode::SUCCESS &&
             parent_size.width == 150 && parent_size.height == 40);
    Probe first_sibling;
    Probe second_sibling;
    VF_CHECK(window.attach(first_sibling) == ErrorCode::SUCCESS &&
             window.attach(second_sibling) == ErrorCode::SUCCESS);
    LayoutConstraints first_layout;
    first_layout.left = layout_pixels(10.0f);
    first_layout.top = layout_pixels(10.0f);
    first_layout.width = layout_percent(25.0f);
    first_layout.height = layout_pixels(20.0f);
    LayoutConstraints second_layout = first_layout;
    second_layout.left = layout_pixels(220.0f);
    VF_CHECK(window.set_layout(first_sibling, first_layout) == ErrorCode::SUCCESS &&
             window.set_layout(second_sibling, second_layout) ==
                 ErrorCode::SUCCESS);
    ObservationSnapshot baseline;
    ObservationRevision cursor = 0;
    VF_CHECK(window.observation_subscribe(baseline, cursor) ==
             ErrorCode::SUCCESS &&
             baseline.controls.size() == 4);
    const auto first_identity = baseline.controls[2].identity;
    const auto second_identity = baseline.controls[3].identity;
    VF_CHECK(first_sibling.set_size({1, 20}) == ErrorCode::SUCCESS);
    VF_CHECK(window.observation_subscribe(baseline, cursor) ==
             ErrorCode::SUCCESS && window.relayout() == ErrorCode::SUCCESS);
    std::vector<ObservationChange> relayout_changes;
    VF_CHECK(window.observation_changes(cursor, relayout_changes) ==
             ErrorCode::SUCCESS);
    bool restored_first = false;
    for (const auto& change : relayout_changes) {
        if (change.kind == ObservationChangeKind::PROPERTY &&
            change.identity == first_identity &&
            change.property_name == "width") {
            restored_first = true;
            break;
        }
    }
    VF_CHECK(restored_first);
    VF_CHECK(window.observation_subscribe(baseline, cursor) ==
             ErrorCode::SUCCESS);
    VF_CHECK(window.set_size(900, 500) == ErrorCode::SUCCESS);
    std::vector<ObservationChange> changes;
    VF_CHECK(window.observation_changes(cursor, changes) == ErrorCode::SUCCESS);
    std::size_t first_change = changes.size();
    std::size_t second_change = changes.size();
    for (std::size_t index = 0; index < changes.size(); ++index) {
        if (changes[index].kind != ObservationChangeKind::PROPERTY) {
            continue;
        }
        if (changes[index].identity == first_identity &&
            first_change == changes.size()) {
            first_change = index;
        }
        if (changes[index].identity == second_identity &&
            second_change == changes.size()) {
            second_change = index;
        }
    }
    VF_CHECK(first_change < second_change);
    VF_CHECK(window.clear_layout(first_sibling) == ErrorCode::SUCCESS &&
             window.clear_layout(second_sibling) == ErrorCode::SUCCESS &&
             window.detach(second_sibling) == ErrorCode::SUCCESS &&
             window.detach(first_sibling) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(parent) == ErrorCode::INVALID_STATE);
    VF_CHECK(window.detach(child) == ErrorCode::SUCCESS);
    bool attached = true;
    VF_CHECK(child.set_position({40, 30}) == ErrorCode::SUCCESS &&
             child.is_attached(attached) == ErrorCode::SUCCESS && !attached &&
             child.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(window.detach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
