// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    struct Probe : Control {
        int gained = 0;
        int lost = 0;
        HWND native = nullptr;

        void on_focus_gained() noexcept override {
            native = GetFocus();
            ++gained;
        }
        void on_focus_lost() noexcept override { ++lost; }
        bool on_context_menu(const ContextMenuEvent& event) noexcept override {
            return event.keyboard;
        }
    };

    struct Passive final : Control {
        bool on_tab_stop() const noexcept override { return false; }
    };

    struct Redirecting final : Control {
        explicit Redirecting(Probe& target) noexcept : target_(target) {}

        bool on_tab_stop() const noexcept override { return false; }
        void on_descendant_focus(Control&) noexcept override {
            (void)target_.focus();
        }

    private:
        Probe& target_;
    };
}  // namespace

int main() {
    using namespace view_ferry;
    Probe first, second, nested, last, redirected, destination;
    Passive parent;
    Redirecting redirector(destination);
    MainWindows window;
    bool focused = false;

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(first) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(second) == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(first.show() == ErrorCode::SUCCESS);
    VF_CHECK(second.show() == ErrorCode::SUCCESS);

    VF_CHECK(first.focus_if_unset() == ErrorCode::SUCCESS);
    VF_CHECK(second.focus_if_unset() == ErrorCode::SUCCESS);
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(second.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(first.gained == 1 && first.lost == 0);

    VF_CHECK(second.focus() == ErrorCode::SUCCESS);
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(second.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(first.gained == 1 && first.lost == 1);
    VF_CHECK(second.gained == 1 && second.lost == 0);

    VF_CHECK(second.hide() == ErrorCode::SUCCESS);
    VF_CHECK(second.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(second.lost == 1);
    VF_CHECK(first.focus() == ErrorCode::SUCCESS);
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && focused);

    VF_CHECK(window.attach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(nested, parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(last) == ErrorCode::SUCCESS);
    VF_CHECK(parent.disable() == ErrorCode::SUCCESS);
    VF_CHECK(nested.focus() == ErrorCode::INVALID_STATE);
    VF_CHECK(PostMessageW(first.native, WM_KEYDOWN, VK_TAB, 0));
    VF_CHECK(last.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(parent.enable() == ErrorCode::SUCCESS);
    VF_CHECK(PostMessageW(last.native, WM_KEYDOWN, VK_SHIFT, 1));
    VF_CHECK(PostMessageW(last.native, WM_KEYDOWN, VK_TAB, 1));
    VF_CHECK(nested.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(PostMessageW(nested.native, WM_KEYUP, VK_SHIFT, 1));

    VF_CHECK(parent.disable() == ErrorCode::SUCCESS);
    VF_CHECK(nested.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(nested.lost == 1);
    const auto root = GetAncestor(nested.native, GA_ROOT);
    VF_CHECK(PostMessageW(root, WM_KEYDOWN, VK_TAB, 0));
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && focused);

    VF_CHECK(parent.enable() == ErrorCode::SUCCESS);
    VF_CHECK(nested.focus() == ErrorCode::SUCCESS);
    VF_CHECK(parent.hide() == ErrorCode::SUCCESS);
    VF_CHECK(nested.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(nested.lost == 2);
    VF_CHECK(PostMessageW(root, WM_KEYDOWN, VK_TAB, 0));
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(PostMessageW(first.native, WM_KEYDOWN, VK_TAB, 0));
    VF_CHECK(last.is_focused(focused) == ErrorCode::SUCCESS && focused);

    // A menu can finish without forwarding the release to the control.
    VF_CHECK(PostMessageW(last.native, WM_KEYDOWN, VK_SHIFT, 1));
    VF_CHECK(PostMessageW(last.native, WM_CONTEXTMENU,
                          reinterpret_cast<WPARAM>(last.native), -1));
    VF_CHECK(PostMessageW(last.native, WM_KEYDOWN, VK_TAB, 1));
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && focused);

    VF_CHECK(parent.show() == ErrorCode::SUCCESS);
    VF_CHECK(nested.focus() == ErrorCode::SUCCESS);
    VF_CHECK(window.hide() == ErrorCode::SUCCESS);
    VF_CHECK(nested.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(nested.lost == 3);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(first.focus() == ErrorCode::SUCCESS);

    VF_CHECK(window.detach(last) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(nested) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(second) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(first) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(destination) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(redirector) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(redirected, redirector) == ErrorCode::SUCCESS);
    VF_CHECK(redirected.focus() == ErrorCode::WINDOW_OPERATION_FAILED);
    VF_CHECK(destination.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(destination.gained == 1 && redirected.gained == 0);
    VF_CHECK(window.detach(redirected) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(redirector) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(destination) == ErrorCode::SUCCESS);

    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
