// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/scroll_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    struct Content final : Control {
        HWND native = nullptr;
        void on_focus_gained() noexcept override { native = GetFocus(); }
        void on_key_down(const KeyEvent& event) noexcept override {
            if (event.key != VK_F7 && event.key != VK_F8 &&
                event.key != VK_F9) {
                return;
            }
            // Send each capture sequence on the UI thread so unrelated
            // screen pointer movement cannot interrupt the synthetic gesture.
            const HWND view = GetParent(native);
            const auto thumb = MAKELPARAM(154, 12);
            const auto bottom = MAKELPARAM(154, 97);
            SendMessageW(view, WM_LBUTTONDOWN, MK_LBUTTON, thumb);
            if (event.key == VK_F7) {
                SendMessageW(view, WM_CANCELMODE, 0, 0);
            } else if (event.key == VK_F8) {
                SetCapture(native);
            }
            SendMessageW(view, WM_MOUSEMOVE, MK_LBUTTON, bottom);
            SendMessageW(view, WM_LBUTTONUP, 0, bottom);
            if (GetCapture() == native) {
                ReleaseCapture();
            }
        }

        ErrorCode on_measure(int width,
                             ControlSize& size) const noexcept override {
            size = {width, width < 155 ? 400 : 100};
            return ErrorCode::SUCCESS;
        }
    };

    COLORREF pixel(HWND window, int x, int y) noexcept {
        InvalidateRect(window, nullptr, FALSE);
        SendMessageW(window, WM_PAINT, 0, 0);
        const HDC dc = GetDC(window);
        if (!dc) {
            return CLR_INVALID;
        }
        GdiFlush();
        const auto result = GetPixel(dc, x, y);
        ReleaseDC(window, dc);
        return result;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    const auto ok = ErrorCode::SUCCESS;
    Content content;
    ScrollView view;
    MainWindows window;
    VF_CHECK(view.set_size({160, 100}) == ok);
    ControlSize size = {};
    VF_CHECK(view.viewport_size(size) == ok && size.width == 160);
    VF_CHECK(view.set_vertical_scrollbar(true) == ok);
    VF_CHECK(view.viewport_size(size) == ok && size.width == 148);
    VF_CHECK(view.set_auto_size(true) == ok && view.set_content(content) == ok);
    VF_CHECK(window.construct() == ok && window.attach(view) == ok);
    VF_CHECK(window.show() == ok && content.focus() == ok && content.native);
    const HWND native = GetParent(content.native);
    VF_CHECK(native);
    VF_CHECK(view.content_size(size) == ok && size.width == 148 &&
             size.height == 400);
    auto theme = light_theme();
    theme.track = 0x112233;
    theme.muted = 0x446688;
    theme.focus = theme.muted;
    theme.disabled_text = 0x7799BB;
    VF_CHECK(window.set_theme(theme) == ok);
    VF_CHECK(pixel(native, 154, 80) == RGB(0x11, 0x22, 0x33));
    VF_CHECK(pixel(native, 154, 12) == RGB(0x44, 0x66, 0x88));

    const auto down = [&](int y) {
        SendMessageW(native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(154, y));
    };
    const auto move = [&](int y) {
        SendMessageW(native, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(154, y));
    };
    const auto up = [&](int y) {
        SendMessageW(native, WM_LBUTTONUP, 0, MAKELPARAM(154, y));
    };
    ControlPosition offset = {};
    down(80);
    up(80);
    VF_CHECK(view.scroll_offset(offset) == ok && offset.y == 100);
    down(5);
    up(5);
    VF_CHECK(view.scroll_offset(offset) == ok && offset.y == 0);
    SendMessageW(content.native, WM_KEYDOWN, VK_F9, 0);
    VF_CHECK(view.scroll_offset(offset) == ok && offset.y == 300);
    bool focused = false;
    VF_CHECK(content.is_focused(focused) == ok && focused);

    VF_CHECK(view.set_scroll_offset({0, 0}) == ok);
    SendMessageW(content.native, WM_KEYDOWN, VK_F7, 0);
    VF_CHECK(view.scroll_offset(offset) == ok && offset.y == 0);
    SendMessageW(content.native, WM_KEYDOWN, VK_F8, 0);
    VF_CHECK(view.scroll_offset(offset) == ok && offset.y == 0);
    down(12);
    VF_CHECK(view.disable() == ok);
    VF_CHECK(view.set_scroll_offset({0, 0}) == ok);
    VF_CHECK(pixel(native, 154, 12) == RGB(0x77, 0x99, 0xBB));
    VF_CHECK(view.enable() == ok);
    move(97);
    VF_CHECK(view.scroll_offset(offset) == ok && offset.y == 0);
    down(12);
    VF_CHECK(view.hide() == ok && view.show() == ok);
    VF_CHECK(view.set_scroll_offset({0, 0}) == ok);
    move(97);
    VF_CHECK(view.scroll_offset(offset) == ok && offset.y == 0);

    // Manual horizontal overflow still leaves the strip exposed.
    VF_CHECK(view.set_content_size({200, 400}) == ok);
    VF_CHECK(view.set_scroll_offset({20, 0}) == ok);
    VF_CHECK(pixel(native, 154, 80) == RGB(0x11, 0x22, 0x33));
    VF_CHECK(view.set_vertical_scrollbar(false) == ok);
    VF_CHECK(view.viewport_size(size) == ok && size.width == 160);
    VF_CHECK(view.set_content_size({90, 90}) == ok);
    VF_CHECK(view.set_vertical_scrollbar(true) == ok);
    VF_CHECK(view.viewport_size(size) == ok && size.width == 148);
    VF_CHECK(pixel(native, 154, 80) == RGB(255, 255, 255));
    VF_CHECK(view.scroll_offset(offset) == ok && offset.x == 0 &&
             offset.y == 0);
    VF_CHECK(window.destruct() == ok);
    return 0;
}
