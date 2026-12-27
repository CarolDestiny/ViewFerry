// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <view_ferry/list_view.hpp>
#include <view_ferry/main_windows.hpp>

#include "../../main_windows/test/x11_test_window.hpp"

namespace {
    using namespace view_ferry;
    using namespace view_ferry_test;
    constexpr auto OK = ErrorCode::SUCCESS;

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

    struct Container final : Control {
        std::atomic<unsigned> wheel_events{0};
        bool on_tab_stop() const noexcept override { return false; }
        bool on_mouse_wheel(int) noexcept override {
            ++wheel_events;
            return true;
        }
    };

    struct List final : ListView {
        std::thread::id ui;
        std::atomic<bool> coherent{true};
        std::atomic<unsigned> selections{0};
        std::atomic<unsigned> edits{0};
        std::atomic<unsigned> menus{0};
        std::atomic<std::size_t> reported{NO_SELECTION};
        std::atomic<std::size_t> edited{NO_SELECTION};
        std::atomic<int> x{0};
        std::atomic<int> y{0};
        std::atomic<bool> keyboard_menu{false};

        ErrorCode on_observation_attached() noexcept override {
            ui = std::this_thread::get_id();
            return ListView::on_observation_attached();
        }

        void on_selection_changed(std::size_t index) noexcept override {
            std::size_t live = NO_SELECTION;
            if (std::this_thread::get_id() != ui || current_index(live) != OK ||
                live != index) {
                coherent.store(false);
            }
            reported.store(index);
            ++selections;
        }

        void on_edit_requested() noexcept override {
            ListSelection selected;
            if (std::this_thread::get_id() != ui || selection(selected) != OK) {
                coherent.store(false);
            }
            edited.store(selected.index);
            ++edits;
        }

        bool on_context_menu(const ContextMenuEvent& event) noexcept override {
            if (std::this_thread::get_id() != ui) {
                coherent.store(false);
            }
            x.store(event.position.x);
            y.store(event.position.y);
            keyboard_menu.store(event.keyboard);
            ++menus;
            return true;
        }
    };

    bool selected(const List& list, std::size_t expected) {
        return wait_until(
            [&] { return list.coherent && list.reported == expected; });
    }

    bool published_revision(const MainWindows& window, ModelRevision revision) {
        const auto expected = std::to_string(revision);
        return wait_until([&] {
            ObservationSnapshot snapshot;
            if (window.observation_snapshot(snapshot) != OK) {
                return false;
            }
            for (const auto& control : snapshot.controls) {
                if (control.type != "list_view") {
                    continue;
                }
                for (const auto& field : control.properties) {
                    if (field.name == "model_revision") {
                        return field.value == expected;
                    }
                }
            }
            return false;
        });
    }

    bool exercise() {
        constexpr std::size_t COUNT = 16;
        MutableItemModel model;
        for (std::size_t index = 0; index < COUNT; ++index) {
            ModelItem item;
            item.key = "task-" + std::to_string(index);
            item.text = "任务 " + item.key;
            item.enabled = index != 1;
            ModelChange change;
            VF_CHECK(model.insert(index, item, change) == OK);
        }

        List list;
        Container container;
        MainWindows window;
        const char title[] = "ViewFerry X11 ListView";
        VF_CHECK(window.construct() == OK && window.set_title(title) == OK &&
                 window.set_size(245, 180) == OK);
        VF_CHECK(container.set_position({7, 4}) == OK &&
                 container.set_size({220, 150}) == OK &&
                 list.set_position({13, 14}) == OK &&
                 list.set_size({176, 84}) == OK &&
                 list.set_model(&model) == OK &&
                 window.attach(container) == OK &&
                 window.attach(list, container) == OK && window.show() == OK);
        NativeWindow native;
        const auto theme = light_theme();
        VF_CHECK(native.ready() &&
                 wait_until([&] { return native.find(title); }));
        VF_CHECK(wait_until([&] { return native.is_mapped(true); }));
        VF_CHECK(wait_until(
            [&] { return native.has_color(190, 32, theme.surface); }));

        VF_CHECK(native.stroke(XK_Tab) && wait_until([&] {
                     bool focused = false;
                     return list.is_focused(focused) == OK && focused;
                 }));
        VF_CHECK(native.click(31, 26) && selected(list, 0));
        VF_CHECK(wait_until(
            [&] { return native.has_color(190, 32, theme.selection); }));
        VF_CHECK(native.stroke(XK_Down) && selected(list, 2));
        VF_CHECK(native.stroke(XK_Up) && selected(list, 0));
        VF_CHECK(native.stroke(XK_End) && selected(list, COUNT - 1));
        VF_CHECK(wait_until(
            [&] { return native.has_color(190, 88, theme.selection); }));
        VF_CHECK(native.wheel(38, 29, -120) &&
                 wait_until([&] { return container.wheel_events == 1; }));
        VF_CHECK(native.stroke(XK_Home) && selected(list, 0));

        // An unavailable row and modified F2 must leave the current row alone.
        VF_CHECK(native.click(37, 53) &&
                 native.stroke(XK_F2, XCB_MOD_MASK_SHIFT) &&
                 native.stroke(XK_F2, XCB_MOD_MASK_CONTROL) &&
                 native.stroke(XK_F2) &&
                 wait_until([&] { return list.edits == 1; }));
        VF_CHECK(list.edited == 0 && selected(list, 0));
        VF_CHECK(native.click(31, 26, XCB_BUTTON_INDEX_3) &&
                 wait_until([&] { return list.menus == 1; }));
        VF_CHECK(!list.keyboard_menu && list.x == 11 && list.y == 8);
        VF_CHECK(native.stroke(XK_F10, XCB_MOD_MASK_SHIFT) &&
                 wait_until([&] { return list.menus == 2; }));
        VF_CHECK(list.keyboard_menu && list.x == 0 && list.y == 0);

        VF_CHECK(native.wheel(38, 29, -120) && wait_until([&] {
                     return native.has_color(190, 32, theme.surface);
                 }));
        VF_CHECK(selected(list, 0) && container.wheel_events == 1);
        VF_CHECK(native.click(31, 26) && selected(list, 3));

        // Do not query ListView to force a reread. Its model notification must
        // publish the revision and moved selection while the UI is idle.
        std::atomic<bool> inserted{false};
        std::thread writer([&] {
            ModelItem item;
            item.key = "inserted";
            item.text = "Inserted";
            ModelChange change;
            inserted = model.insert(0, item, change) == OK;
        });
        writer.join();
        VF_CHECK(inserted && selected(list, 4) &&
                 published_revision(window, model.revision()));
        ListSelection snapshot;
        VF_CHECK(list.selection(snapshot) == OK && snapshot.index == 4 &&
                 snapshot.item.key == "task-3");

        VF_CHECK(wait_until(
            [&] { return native.has_color(190, 60, theme.selection); }));
        const auto before_update = native.pixels(28, 50, 130, 20);
        VF_CHECK(!before_update.empty());
        const auto callbacks = list.selections.load();
        ModelItem updated = snapshot.item;
        updated.text = "目录仍可选择 / Updated task";
        ModelChange change;
        VF_CHECK(model.update(4, updated, change) == OK &&
                 published_revision(window, model.revision()) &&
                 wait_until([&] {
                     const auto drawn = native.pixels(28, 50, 130, 20);
                     return drawn.size() == before_update.size() &&
                            drawn != before_update;
                 }));
        VF_CHECK(list.selections == callbacks && selected(list, 4));
        VF_CHECK(model.remove(4, change) == OK &&
                 published_revision(window, model.revision()) &&
                 selected(list, ListView::NO_SELECTION));

        VF_CHECK(native.stroke(XK_F2) && native.stroke(XK_Home) &&
                 selected(list, 0) && list.edits == 1 && list.coherent);
        VF_CHECK(native.request_close() && window.wait_closed() == OK &&
                 !native.exists() && window.destruct() == OK);
        return true;
    }
}  // namespace

int main() { return exercise() ? 0 : 1; }
