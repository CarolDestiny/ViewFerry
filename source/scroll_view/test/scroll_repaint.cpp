// SPDX-License-Identifier: Apache-2.0

#include <dwmapi.h>
#include <windows.h>

#include <chrono>
#include <cstdio>
#include <thread>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/panel.hpp>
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
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr int HEIGHT = 252;
    constexpr int SAMPLE_WIDTH = 165;
    constexpr COLORREF BACKGROUND = RGB(29, 51, 73);

    struct Marker {
        Rect bounds;
        Color color;
    };

    constexpr Marker MARKERS[] = {
        {{32, 32, 208, 32}, {0xD0, 0x4B, 0x3C, 255}},
        {{32, 194, 208, 56}, {0x43, 0xA0, 0x5B, 255}},
        {{32, 444, 100, 32}, {0xED, 0x9F, 0x2F, 255}},
        {{144, 444, 96, 32}, {0x6F, 0x6E, 0xD5, 255}},
    };

    struct Tile final : Control {
        explicit Tile(Color color) noexcept : color_(color) {}

        void on_draw(const ControlDrawEvent& event) noexcept override {
            (void)event.context.fill_rect(event.context.bounds(), color_);
        }

    private:
        Color color_;
    };

    struct ScreenSample {
        HDC screen = GetDC(nullptr);
        HDC dc = screen ? CreateCompatibleDC(screen) : nullptr;
        HBITMAP pixels =
            dc ? CreateCompatibleBitmap(screen, SAMPLE_WIDTH, HEIGHT) : nullptr;
        HGDIOBJ previous = pixels ? SelectObject(dc, pixels) : nullptr;

        ~ScreenSample() {
            if (previous) {
                SelectObject(dc, previous);
            }
            if (pixels) {
                DeleteObject(pixels);
            }
            if (dc) {
                DeleteDC(dc);
            }
            if (screen) {
                ReleaseDC(nullptr, screen);
            }
        }
    };

    LayoutConstraints place(int x, int y, int width, int height) noexcept {
        return {layout_pixels(static_cast<float>(x)),
                layout_pixels(static_cast<float>(y)),
                {},
                {},
                width == 0 ? layout_stretch()
                           : layout_pixels(static_cast<float>(width)),
                layout_pixels(static_cast<float>(height))};
    }

    bool verify_frame(HWND window, int offset) {
        POINT origin = {};
        ScreenSample sample;
        if (!sample.previous || !ClientToScreen(window, &origin)) {
            return false;
        }
        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::milliseconds(700);
        int bad_x = 0;
        int bad_y = 0;
        COLORREF expected = 0;
        COLORREF actual = CLR_INVALID;
        do {
            // Sample the composited frame after ordinary pending paints.
            // Invalidating the tree here would hide stale pixels.
            (void)DwmFlush();
            if (!BitBlt(sample.dc, 0, 0, SAMPLE_WIDTH, HEIGHT, sample.screen,
                        origin.x, origin.y, SRCCOPY)) {
                return false;
            }
            bool correct = true;
            for (int x : {56, 164}) {
                for (int y = 4; y < HEIGHT; y += 8) {
                    expected = BACKGROUND;
                    for (const auto& marker : MARKERS) {
                        const auto rect = marker.bounds;
                        if (x >= rect.x && x < rect.x + rect.width &&
                            y + offset >= rect.y &&
                            y + offset < rect.y + rect.height) {
                            const auto color = marker.color;
                            expected = RGB(color.r, color.g, color.b);
                            break;
                        }
                    }
                    actual = GetPixel(sample.dc, x, y);
                    if (actual != expected) {
                        bad_x = x;
                        bad_y = y;
                        correct = false;
                        break;
                    }
                }
                if (!correct) {
                    break;
                }
            }
            if (correct) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        } while (std::chrono::steady_clock::now() < deadline);
        std::fprintf(stderr,
                     "Offset %d, pixel (%d, %d), expected %06lX, "
                     "got %06lX\n",
                     offset, bad_x, bad_y, static_cast<unsigned long>(expected),
                     static_cast<unsigned long>(actual));
        return false;
    }
}  // namespace

int main() {
    using namespace view_ferry;
    // Screen pixels and HWND coordinates use the same units in this process.
    (void)SetProcessDPIAware();
    Tile header(MARKERS[0].color), detail(MARKERS[1].color);
    Tile left(MARKERS[2].color), right(MARKERS[3].color);
    Panel body, footer, page;
    ScrollView viewport;
    MainWindows window;
    VF_CHECK(body.add_child(header, place(32, 16, 208, 32)) == OK);
    VF_CHECK(body.add_child(detail, place(32, 178, 208, 56)) == OK);
    VF_CHECK(footer.add_child(left, place(32, 12, 100, 32)) == OK);
    VF_CHECK(footer.add_child(right, place(144, 12, 96, 32)) == OK);
    VF_CHECK(page.add_child(body, place(0, 16, 0, 288)) == OK);
    VF_CHECK(page.add_child(footer, place(0, 432, 0, 56)) == OK);
    VF_CHECK(viewport.set_content_size({300, 700}) == OK);
    VF_CHECK(viewport.set_vertical_scrollbar(true) == OK);
    VF_CHECK(viewport.set_content(page) == OK);

    auto theme = light_theme();
    theme.background = 0x1D3349;
    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.set_title("ViewFerry Scroll Repaint Test") == OK);
    VF_CHECK(window.set_position(54, 54) == OK);
    VF_CHECK(window.set_size(460, HEIGHT) == OK);
    VF_CHECK(window.set_theme(theme) == OK);
    VF_CHECK(window.attach(viewport) == OK);
    VF_CHECK(window.set_layout(viewport, {}) == OK);
    const HWND parent = FindWindowW(nullptr, L"ViewFerry Scroll Repaint Test");
    VF_CHECK(parent);
    const HWND native =
        FindWindowExW(parent, nullptr, L"ViewFerry.Control", nullptr);
    VF_CHECK(native);
    VF_CHECK(window.show() == OK);
    VF_CHECK(verify_frame(native, 0));
    VF_CHECK(window.set_size(312, HEIGHT) == OK);
    // First reveal only the top portion of the footer. Subsequent moves
    // should show each tile once with clean pixels at its previous position.
    for (int offset : {0, 80, 208, 256, 304, 448, 256, 0}) {
        VF_CHECK(viewport.set_scroll_offset({0, offset}) == OK);
        ControlPosition current = {};
        VF_CHECK(viewport.scroll_offset(current) == OK && current.y == offset);
        VF_CHECK(verify_frame(native, offset));
    }
    VF_CHECK(viewport.set_scroll_offset({0, 208}) == OK);
    VF_CHECK(verify_frame(native, 208));
    VF_CHECK(viewport.set_scroll_offset({0, 256}) == OK);
    VF_CHECK(viewport.set_scroll_offset({0, 304}) == OK);
    VF_CHECK(verify_frame(native, 304));
    VF_CHECK(window.destruct() == OK);
    return 0;
}
