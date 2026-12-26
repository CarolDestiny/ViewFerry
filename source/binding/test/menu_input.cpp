// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <thread>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/menu_binding.hpp>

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

    struct Commands final : Menu {
        MutableItemModel model;
        std::atomic<HWND> native{nullptr};
        std::atomic<unsigned> actions{0};
        std::atomic<bool> valid{true};

        void on_focus_gained() noexcept override { native = GetFocus(); }

        void on_action(const MenuAction& action) noexcept override {
            ModelItem item;
            ModelChange change;
            if (action.source != MenuActionSource::KEYBOARD ||
                model.item(0, item) != OK || action.id != item.key ||
                action.id != "pause") {
                valid = false;
                return;
            }
            item.enabled = false;
            if (model.update(0, item, change) != OK || action.id != "pause") {
                valid = false;
            }
            ++actions;
        }

        bool replace(const char* id) {
            ErrorCode result = ErrorCode::INVALID_STATE;
            std::thread worker([&] {
                ModelItem item;
                item.key = id;
                item.text = id;
                ModelChange change;
                result = model.update(0, item, change);
            });
            worker.join();
            return result == OK;
        }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    Commands menu;
    MainWindows window;
    MenuBindingTarget target(menu);
    ItemBinding link;
    ModelItem row;
    row.key = "start";
    row.text = "Start";
    ModelChange change;
    VF_CHECK(menu.model.insert(0, row, change) == OK);
    VF_CHECK(link.bind(menu.model, target) == OK);
    VF_CHECK(menu.set_size({160, 36}) == OK && window.construct() == OK &&
             window.attach(menu) == OK && window.show() == OK &&
             menu.focus() == OK);
    const auto child = menu.native.load();
    VF_CHECK(child != nullptr);

    // A new command at the same position cannot inherit a pending gesture.
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 12));
    VF_CHECK(menu.replace("stop") && link.applied_revision() == 2);
    SendMessageW(child, WM_LBUTTONUP, 0, MAKELPARAM(8, 12));
    VF_CHECK(menu.actions == 0 && menu.valid);
    SendMessageW(child, WM_KEYDOWN, VK_HOME, 0);
    SendMessageW(child, WM_KEYDOWN, VK_RETURN, 0);
    VF_CHECK(menu.replace("pause") && link.applied_revision() == 3);
    SendMessageW(child, WM_KEYUP, VK_RETURN, 0);
    VF_CHECK(menu.actions == 0 && menu.valid);

    SendMessageW(child, WM_KEYDOWN, VK_HOME, 0);
    SendMessageW(child, WM_KEYDOWN, VK_RETURN, 0);
    SendMessageW(child, WM_KEYUP, VK_RETURN, 0);
    VF_CHECK(menu.actions == 1 && menu.valid && link.applied_revision() == 4);
    VF_CHECK(menu.activate("pause") == ErrorCode::INVALID_STATE);

    VF_CHECK(window.detach(menu) == OK && menu.replace("resume") &&
             link.applied_revision() == 5 && window.attach(menu) == OK);
    VF_CHECK(link.unbind() == OK && menu.replace("unbound"));
    std::vector<MenuItem> items;
    VF_CHECK(menu.items(items) == OK && items.size() == 1 &&
             items[0].id == "resume" && items[0].enabled);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
