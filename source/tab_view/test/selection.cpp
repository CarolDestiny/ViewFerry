// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/tab_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Tabs final : TabView {
        std::atomic<HWND> handle{nullptr};
        std::atomic<unsigned> edits{0};
        std::atomic<std::size_t> last{NO_SELECTION};
        std::atomic<bool> redirect{false};

        void on_focus_gained() noexcept override { handle = GetFocus(); }

        void on_selection_edited(std::size_t selected) noexcept override {
            std::size_t actual = NO_SELECTION;
            VF_CHECK(GetWindowThreadProcessId(handle, nullptr) ==
                     GetCurrentThreadId());
            VF_CHECK(current_index(actual) == OK && actual == selected);
            last = selected;
            ++edits;
            if (redirect.exchange(false)) {
                VF_CHECK(set_current_index(1) == OK);
            }
        }
    };
}  // namespace

int main() {
    Label first, second;
    Tabs tabs;
    MainWindows window;
    VF_CHECK(tabs.add_page(first, "One") == OK &&
             tabs.add_page(second, "Two") == OK && tabs.edits == 0);
    VF_CHECK(tabs.set_size({240, 120}) == OK && window.construct() == OK &&
             window.attach(tabs) == OK && window.show() == OK &&
             tabs.focus() == OK);
    const auto child = tabs.handle.load();
    VF_CHECK(child);
    const auto click = [child](int down, int up) {
        SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(down, 12));
        SendMessageW(child, WM_LBUTTONUP, 0, MAKELPARAM(up, 12));
    };
    const auto key = [child](WPARAM k) {
        SendMessageW(child, WM_KEYDOWN, k, 1);
        SendMessageW(child, WM_KEYUP, k, 1);
    };
    click(32, 32);
    click(32, 160);
    VF_CHECK(tabs.edits == 0);
    click(160, 160);
    VF_CHECK(tabs.edits == 1 && tabs.last == 1);
    key(VK_END);
    VF_CHECK(tabs.edits == 1);
    tabs.redirect = true;
    key(VK_LEFT);
    std::size_t actual = TabView::NO_SELECTION;
    VF_CHECK(tabs.edits == 2 && tabs.last == 0 &&
             tabs.current_index(actual) == OK && actual == 1);
    VF_CHECK(tabs.set_current_index(0) == OK);
    VF_CHECK(tabs.disable() == OK);
    key(VK_END);
    click(160, 160);
    VF_CHECK(tabs.edits == 2 && tabs.current_index(actual) == OK &&
             actual == 0);
    VF_CHECK(window.close() == OK && window.destruct() == OK);
    return 0;
}
