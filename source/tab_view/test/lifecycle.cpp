// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/tab_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct Probe final : view_ferry::TabView {
        HWND native = nullptr;
        void on_focus_gained() noexcept override { native = GetFocus(); }
    };

    int visible_title_pixels(HWND window) {
        InvalidateRect(window, nullptr, FALSE);
        SendMessageW(window, WM_PAINT, 0, 0);
        constexpr int width = 80;
        constexpr int height = 20;
        const HDC source = GetDC(window);
        if (!source) return -1;
        const HDC copy = CreateCompatibleDC(source);
        BITMAPINFO format = {};
        format.bmiHeader.biSize = sizeof(format.bmiHeader);
        format.bmiHeader.biWidth = width;
        format.bmiHeader.biHeight = -height;
        format.bmiHeader.biPlanes = 1;
        format.bmiHeader.biBitCount = 32;
        format.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        const HBITMAP image = CreateDIBSection(source, &format, DIB_RGB_COLORS,
                                               &bits, nullptr, 0);
        const auto previous =
            copy && image ? SelectObject(copy, image) : nullptr;
        int dark_pixels = -1;
        if (previous && previous != HGDI_ERROR &&
            BitBlt(copy, 0, 0, width, height, source, 10, 4, SRCCOPY)) {
            dark_pixels = 0;
            const auto* pixels = static_cast<const DWORD*>(bits);
            for (int i = 0; i < width * height; ++i) {
                // The high bit of each color component is zero for dark text.
                dark_pixels += (pixels[i] & 0x00808080u) == 0;
            }
        }
        if (previous && previous != HGDI_ERROR) SelectObject(copy, previous);
        if (image) DeleteObject(image);
        if (copy) DeleteDC(copy);
        ReleaseDC(window, source);
        return dark_pixels;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    Label first;
    Label second;
    Probe tabs;
    MainWindows window;
    const auto ok = ErrorCode::SUCCESS;
    VF_CHECK(tabs.set_size({200, 140}) == ok);
    VF_CHECK(tabs.add_page(first, "First") == ErrorCode::SUCCESS);
    VF_CHECK(tabs.add_page(second, "Second") == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(tabs) == ErrorCode::SUCCESS);
    bool attached = false;
    VF_CHECK(first.is_attached(attached) == ErrorCode::SUCCESS && attached);
    VF_CHECK(second.is_attached(attached) == ErrorCode::SUCCESS && attached);
    VF_CHECK(second.is_visible(attached) == ErrorCode::SUCCESS && !attached);
    VF_CHECK(tabs.set_current_index(1) == ErrorCode::SUCCESS);
    VF_CHECK(first.is_visible(attached) == ErrorCode::SUCCESS && !attached);
    VF_CHECK(second.is_visible(attached) == ErrorCode::SUCCESS && attached);
    VF_CHECK(window.show() == ok && tabs.focus() == ok && tabs.native);
    bool focused = false;
    std::size_t selected = TabView::NO_SELECTION;
    auto key = [&](WPARAM value) {
        SendMessageW(tabs.native, WM_KEYDOWN, value, 0);
    };
    key(VK_HOME);
    VF_CHECK(tabs.current_index(selected) == ok && selected == 0);
    key(VK_LEFT);
    VF_CHECK(tabs.current_index(selected) == ok && selected == 1);
    key(VK_RIGHT);
    VF_CHECK(tabs.current_index(selected) == ok && selected == 0);
    key(VK_END);
    VF_CHECK(tabs.current_index(selected) == ok && selected == 1);
    VF_CHECK(tabs.set_current_index(TabView::NO_SELECTION) == ok);
    key(VK_RIGHT);
    VF_CHECK(tabs.current_index(selected) == ok && selected == 0);
    SendMessageW(tabs.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(140, 16));
    SendMessageW(tabs.native, WM_LBUTTONUP, 0, MAKELPARAM(140, 16));
    VF_CHECK(tabs.current_index(selected) == ok && selected == 1);
    SendMessageW(tabs.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(30, 16));
    SendMessageW(tabs.native, WM_LBUTTONUP, 0, MAKELPARAM(140, 16));
    VF_CHECK(tabs.current_index(selected) == ok && selected == 1);
    SendMessageW(tabs.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(30, 16));
    SendMessageW(tabs.native, WM_CANCELMODE, 0, 0);
    SendMessageW(tabs.native, WM_LBUTTONUP, 0, MAKELPARAM(30, 16));
    VF_CHECK(tabs.current_index(selected) == ok && selected == 1);
    VF_CHECK(tabs.disable() == ok);
    key(VK_HOME);
    SendMessageW(tabs.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(30, 16));
    SendMessageW(tabs.native, WM_LBUTTONUP, 0, MAKELPARAM(30, 16));
    VF_CHECK(tabs.current_index(selected) == ok && selected == 1);
    VF_CHECK(tabs.enable() == ok && second.focus() == ok);
    VF_CHECK(tabs.set_current_index(0) == ok &&
             tabs.is_focused(focused) == ok && focused);
    VF_CHECK(visible_title_pixels(tabs.native) > 0);
    VF_CHECK(tabs.set_title(first, "") == ok);
    VF_CHECK(visible_title_pixels(tabs.native) == 0);
    VF_CHECK(tabs.set_title(first, "Renamed") == ok);
    VF_CHECK(visible_title_pixels(tabs.native) > 0);
    std::string title;
    VF_CHECK(tabs.set_title(first, "\xff") == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(tabs.title(first, title) == ok && title == "Renamed");

    ControlSize page_size = {};
    ControlPosition page_position = {};
    VF_CHECK(tabs.set_size({122, 100}) == ok);
    VF_CHECK(first.size(page_size) == ok && page_size.width == 122 &&
             page_size.height == 70);
    VF_CHECK(second.size(page_size) == ok && page_size.width == 122 &&
             page_size.height == 70);

    auto theme = light_theme();
    theme.font_size = 30.0f;
    theme.spacing = 10;
    VF_CHECK(window.set_theme(theme) == ok);
    VF_CHECK(second.position(page_position) == ok && page_position.x == 0 &&
             page_position.y == 55);
    VF_CHECK(first.size(page_size) == ok && page_size.height == 45);
    SendMessageW(tabs.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(94, 48));
    SendMessageW(tabs.native, WM_LBUTTONUP, 0, MAKELPARAM(94, 48));
    VF_CHECK(tabs.current_index(selected) == ok && selected == 1);
    const auto root = GetAncestor(tabs.native, GA_ROOT);
    RECT suggested = {};
    VF_CHECK(root && GetWindowRect(root, &suggested));
    SendMessageW(root, WM_DPICHANGED, MAKEWPARAM(144, 144),
                 reinterpret_cast<LPARAM>(&suggested));
    VF_CHECK(second.position(page_position) == ok && page_position.y == 55);
    SendMessageW(tabs.native, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 48));
    SendMessageW(tabs.native, WM_LBUTTONUP, 0, MAKELPARAM(20, 48));
    VF_CHECK(tabs.current_index(selected) == ok && selected == 0);
    VF_CHECK(tabs.set_size({94, 18}) == ok);
    VF_CHECK(second.position(page_position) == ok && page_position.y == 18);
    VF_CHECK(second.size(page_size) == ok && page_size.width == 94 &&
             page_size.height == 1);
    VF_CHECK(tabs.remove_page(first) == ErrorCode::SUCCESS);
    VF_CHECK(tabs.remove_page(second) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(tabs) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
