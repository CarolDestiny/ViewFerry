// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <array>
#include <atomic>
#include <cstdio>
#include <thread>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    using LabelPixels = std::array<COLORREF, 32 * 16>;

    bool read_label(HWND child, LabelPixels& pixels) noexcept {
        SendMessageW(child, WM_PAINT, 0, 0);
        const auto dc = GetDC(child);
        if (!dc) {
            return false;
        }
        bool valid = true;
        for (int i = 0; i < 32 * 16; ++i) {
            pixels[i] = GetPixel(dc, 44 + i % 32, 12 + i / 32);
            if (pixels[i] == CLR_INVALID) {
                valid = false;
            }
        }
        ReleaseDC(child, dc);
        return valid;
    }

    struct Probe final : Button {
        std::atomic<HWND> child{nullptr};
        std::atomic<int> mouse{0};
        std::atomic<int> keyboard{0};
        std::atomic<bool> custom_draw{false};
        std::atomic<bool> valid{true};
        std::atomic<bool> steal{false};

        void on_focus_gained() noexcept override { child = GetFocus(); }
        void on_draw(const ControlDrawEvent&) noexcept override {
            custom_draw = true;
        }
        void on_draw_error(ErrorCode) noexcept override { valid = false; }
        void on_mouse_move(const MouseEvent&) noexcept override {
            if (steal.exchange(false)) {
                SetCapture(GetParent(child.load()));
                ReleaseCapture();
            }
        }
        void on_click(const ButtonClickEvent& event) noexcept override {
            std::string label;
            bool focused = false;
            if (GetCapture() == child.load() ||
                GetWindowThreadProcessId(child.load(), nullptr) !=
                    GetCurrentThreadId() ||
                is_focused(focused) != OK || !focused || text(label) != OK ||
                set_text("clicked") != OK) {
                valid = false;
            }
            if (event.source == ButtonClickSource::MOUSE) {
                ++mouse;
            } else {
                ++keyboard;
            }
        }
    };
}  // namespace

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    Probe button;
    Button other;
    MainWindows a, b;
    std::string text;
    VF_CHECK(button.set_text("ready") == OK &&
             button.set_size({120, 40}) == OK);
    VF_CHECK(other.set_position({130, 0}) == OK &&
             other.set_size({100, 40}) == OK);
    VF_CHECK(a.construct() == OK && a.attach(button) == OK &&
             a.attach(other) == OK);
    VF_CHECK(a.show() == OK && button.focus() == OK);
    HWND child = button.child.load();
    VF_CHECK(child && (GetWindowLongPtrW(child, GWL_STYLE) & WS_CHILD));
    wchar_t name[64] = {};
    VF_CHECK(GetClassNameW(child, name, 64) &&
             lstrcmpW(name, L"ViewFerry.Control") == 0);
    VF_CHECK(button.text(text) == OK && text == "ready");
    LabelPixels blank = {}, labeled = {};
    VF_CHECK(button.set_text("") == OK && read_label(child, blank));
    VF_CHECK(button.set_text("ready") == OK && read_label(child, labeled));
    VF_CHECK(blank != labeled && !button.custom_draw && button.valid);
    VF_CHECK(button.set_text("\xff") == ErrorCode::INVALID_ARGUMENT);
    std::thread worker([&] {
        if (button.set_text("worker") != OK) {
            button.valid = false;
        }
    });
    worker.join();
    VF_CHECK(button.text(text) == OK && text == "worker");
    const LPARAM inside = MAKELPARAM(2, 5);
    const LPARAM outside = MAKELPARAM(-1, 5);
    const auto down = [&] {
        SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, inside);
    };
    const auto up = [&] { SendMessageW(child, WM_LBUTTONUP, 0, inside); };
    const auto key = [&](UINT message, WPARAM code) {
        SendMessageW(child, message, code, 1);
    };
    up();
    SendMessageW(child, WM_RBUTTONDOWN, MK_RBUTTON, inside);
    SendMessageW(child, WM_RBUTTONUP, 0, inside);
    SendMessageW(child, WM_MBUTTONDOWN, MK_MBUTTON, inside);
    SendMessageW(child, WM_MBUTTONUP, 0, inside);
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, outside);
    up();
    down();
    SendMessageW(child, WM_LBUTTONUP, 0, MAKELPARAM(120, 39));
    VF_CHECK(button.mouse == 0);
    down();
    GUITHREADINFO info = {};
    info.cbSize = sizeof(info);
    VF_CHECK(
        GetGUIThreadInfo(GetWindowThreadProcessId(child, nullptr), &info) &&
        info.hwndCapture == child);
    SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, outside);
    SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, inside);
    up();
    up();
    VF_CHECK(button.mouse == 1 && button.text(text) == OK && text == "clicked");
    down();
    button.steal = true;
    SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, inside);
    up();
    down();
    SendMessageW(child, WM_CANCELMODE, 0, 0);
    up();
    down();
    VF_CHECK(button.disable() == OK && button.enable() == OK);
    up();
    down();
    VF_CHECK(button.hide() == OK && button.show() == OK);
    up();
    down();
    VF_CHECK(other.focus() == OK);
    up();
    key(WM_KEYDOWN, VK_SPACE);
    key(WM_KEYUP, VK_SPACE);
    VF_CHECK(button.mouse == 1 && button.keyboard == 0);
    VF_CHECK(button.focus() == OK);
    key(WM_KEYDOWN, VK_SPACE);
    SendMessageW(child, WM_KEYDOWN, VK_SPACE, 1L << 30);
    key(WM_KEYUP, VK_RETURN);
    VF_CHECK(button.keyboard == 0);
    key(WM_KEYUP, VK_SPACE);
    key(WM_KEYUP, VK_SPACE);
    key(WM_KEYDOWN, VK_RETURN);
    key(WM_KEYUP, VK_RETURN);
    VF_CHECK(button.keyboard == 2 && button.valid);
    key(WM_KEYDOWN, VK_RETURN);
    VF_CHECK(other.focus() == OK && button.focus() == OK);
    key(WM_KEYUP, VK_RETURN);
    key(WM_KEYDOWN, VK_SPACE);
    VF_CHECK(a.hide() == OK && a.show() == OK && button.focus() == OK);
    key(WM_KEYUP, VK_SPACE);
    VF_CHECK(button.keyboard == 2);
    VF_CHECK(PostMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, inside) &&
             PostMessageW(child, WM_LBUTTONUP, 0, inside));
    const DWORD start = GetTickCount();
    while (button.mouse == 1 && GetTickCount() - start < 2000) {
        std::this_thread::yield();
    }
    VF_CHECK(button.mouse == 2 && button.valid);
    VF_CHECK(button.set_text("migrate") == OK);
    key(WM_KEYDOWN, VK_SPACE);
    VF_CHECK(button.disable() == OK && button.enable() == OK &&
             button.focus() == OK);
    key(WM_KEYUP, VK_SPACE);
    VF_CHECK(button.keyboard == 2);
    key(WM_KEYDOWN, VK_SPACE);
    VF_CHECK(button.hide() == OK && button.show() == OK &&
             button.focus() == OK);
    key(WM_KEYUP, VK_SPACE);
    VF_CHECK(button.keyboard == 2);
    down();
    VF_CHECK(a.detach(button) == OK && a.close() == OK);
    VF_CHECK(b.construct() == OK && b.attach(button) == OK && b.show() == OK &&
             button.focus() == OK);
    child = button.child.load();
    up();
    VF_CHECK(button.mouse == 2 && button.text(text) == OK && text == "migrate");
    down();
    up();
    VF_CHECK(button.mouse == 3 && button.valid);
    down();
    VF_CHECK(b.close() == OK && button.mouse == 3);
    VF_CHECK(button.text(text) == OK && text == "clicked");
    return 0;
}
