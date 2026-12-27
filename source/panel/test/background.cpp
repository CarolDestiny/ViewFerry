// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <view_ferry/d2d1_control.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/scroll_view.hpp>

#include "control_backend.hpp"
#include "win32_d2d1/control_background.hpp"

#define CHECK(expression)                                                 \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    constexpr auto OK = ErrorCode::SUCCESS;

    void paint(HWND hwnd, const RECT* dirty = nullptr) noexcept {
        CHECK(RedrawWindow(hwnd, dirty, nullptr,
                           RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE));
    }

    struct Canvas final : Panel {
        int paints = 0;
        void on_draw(const ControlDrawEvent& event) noexcept override {
            ++paints;
            CHECK(event.context.fill_rect(event.context.bounds(),
                                          {15, 131, 103, 255}) == OK);
        }
    };

    struct Native final : D2D1Control {
        int paints = 0;
        std::uint32_t background = 0;
        ErrorCode on_draw_d2d1(const D2D1DrawEvent& event) noexcept override {
            ++paints;
            background = event.theme.background;
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            CHECK(SUCCEEDED(event.target.CreateSolidColorBrush(
                D2D1::ColorF(event.theme.accent), brush.GetAddressOf())));
            event.target.FillRectangle(D2D1::RectF(1, 1, 16, 16), brush.Get());
            return OK;
        }
    };

    struct Regions {
        HRGN mixed = CreateRectRgn(0, 0, 0, 0);
        HRGN hole = CreateRectRgn(0, 0, 0, 0);
        ~Regions() {
            if (mixed) {
                DeleteObject(mixed);
            }
            if (hole) {
                DeleteObject(hole);
            }
        }
    };

    struct MemoryDc {
        HDC dc = CreateCompatibleDC(nullptr);
        HBITMAP bitmap = nullptr;
        HGDIOBJ before = nullptr;

        MemoryDc() noexcept {
            BITMAPINFO info = {};
            info.bmiHeader.biSize = sizeof(info.bmiHeader);
            info.bmiHeader.biWidth = 40;
            info.bmiHeader.biHeight = -28;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            void* pixels = nullptr;
            bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels,
                                      nullptr, 0);
            if (bitmap) {
                before = SelectObject(dc, bitmap);
            }
        }

        ~MemoryDc() {
            if (before) {
                SelectObject(dc, before);
            }
            if (bitmap) {
                DeleteObject(bitmap);
            }
            if (dc) {
                DeleteDC(dc);
            }
        }
    };

    void check_pixels_offscreen() {
        MemoryDc memory;
        CHECK(memory.dc && memory.bitmap && memory.before);
        Regions region;
        CHECK(region.mixed && region.hole);
        const RECT full = {0, 0, 40, 28};
        constexpr std::uint32_t SENTINEL = 0x85512c;
        CHECK(control_detail::paint_flat_background(memory.dc, full,
                                                    SENTINEL) == OK);
        CHECK(SetRectRgn(region.mixed, 2, 2, 22, 21));
        CHECK(SetRectRgn(region.hole, 26, 6, 38, 23));
        CHECK(CombineRgn(region.mixed, region.mixed, region.hole, RGN_OR) ==
              COMPLEXREGION);
        CHECK(SetRectRgn(region.hole, 6, 8, 15, 16));
        CHECK(CombineRgn(region.mixed, region.mixed, region.hole, RGN_DIFF) ==
              COMPLEXREGION);
        CHECK(SelectClipRgn(memory.dc, region.mixed) == COMPLEXREGION);

        constexpr std::uint32_t BACKGROUND = 0x126ab3;
        CHECK(control_detail::paint_flat_background(memory.dc, full,
                                                    BACKGROUND) == OK);
        CHECK(SelectClipRgn(memory.dc, nullptr) != ERROR);
        CHECK(GetPixel(memory.dc, 4, 4) == RGB(0x12, 0x6a, 0xb3));
        CHECK(GetPixel(memory.dc, 27, 16) == RGB(0x12, 0x6a, 0xb3));
        CHECK(GetPixel(memory.dc, 9, 11) == RGB(0x85, 0x51, 0x2c));
        CHECK(GetPixel(memory.dc, 24, 11) == RGB(0x85, 0x51, 0x2c));
        CHECK(GetPixel(memory.dc, 0, 0) == RGB(0x85, 0x51, 0x2c));
        std::puts(
            "DIB pixels match the theme color and preserve the clip holes");
    }

    struct Inspect final : control_detail::ExtensionRequest {
        Inspect(Panel& flat, Canvas& canvas, Native& native, ScrollView& scroll,
                Panel& content) noexcept
            : flat(*Backend::get(flat)),
              canvas(canvas),
              native(native),
              scroll(*Backend::get(scroll)),
              content(*Backend::get(content)) {}

        ErrorCode apply() noexcept override {
            auto& portable = *Backend::get(canvas);
            auto& custom = *Backend::get(native);
            CHECK(flat.background_only && !flat.native_paint);
            CHECK(!portable.background_only && !portable.native_paint);
            CHECK(custom.native_paint);
            CHECK(scroll.background_only && scroll.native_paint);
            CHECK(content.background_only && !content.native_paint);
            CHECK(flat.has_error && custom.has_error);
            CHECK(flat.theme.background == background);
            const auto portable_before = canvas.paints;
            const auto native_before = native.paints;
            paint(flat.window);
            paint(portable.window);
            paint(custom.window);
            paint(scroll.window);
            paint(content.window);
            CHECK(canvas.paints > portable_before &&
                  native.paints > native_before &&
                  native.background == background);
            CHECK(portable.d2d_initialized && custom.d2d_initialized &&
                  scroll.d2d_initialized);
            CHECK(!flat.d2d_target && !flat.d2d_initialized &&
                  flat.d2d_brushes.empty());
            CHECK(!content.d2d_target && !content.d2d_initialized &&
                  content.d2d_brushes.empty());
            const auto error = custom.theme.error;
            const auto brush_key = 0xff000000u | ((error >> 16) & 0xffu) |
                                   (error & 0xff00u) | ((error & 0xffu) << 16);
            CHECK(custom.d2d_brushes.count(brush_key) == 1);

            const RECT first = {1, 1, 12, 9};
            const RECT second = {110, 20, 122, 34};
            Regions regions;
            CHECK(regions.mixed);
            CHECK(InvalidateRect(flat.window, &first, FALSE));
            CHECK(InvalidateRect(flat.window, &second, FALSE));
            CHECK(GetUpdateRgn(flat.window, regions.mixed, FALSE) ==
                      COMPLEXREGION &&
                  PtInRegion(regions.mixed, 4, 4) &&
                  !PtInRegion(regions.mixed, 20, 12) &&
                  PtInRegion(regions.mixed, 115, 26));
            CHECK(UpdateWindow(flat.window) &&
                  !GetUpdateRect(flat.window, nullptr, FALSE));

            if (!after_theme) {
                return OK;
            }

            CHECK(content.position.x == -120 && content.position.y == -240);
            RECT viewport = {};
            CHECK(GetClientRect(scroll.window, &viewport));
            CHECK(GetWindowRgn(content.window, regions.mixed) != ERROR);
            RECT clip = {};
            CHECK(GetRgnBox(regions.mixed, &clip) != ERROR &&
                  clip.left == 120 && clip.right == 120 + viewport.right - 12);

            const auto top = GetAncestor(flat.window, GA_ROOT);
            const auto old = custom.d2d_generation;
            RECT proposed = {};
            CHECK(GetWindowRect(top, &proposed));
            SendMessageW(top, WM_DPICHANGED, MAKELPARAM(144, 144),
                         reinterpret_cast<LPARAM>(&proposed));
            CHECK(!custom.d2d_target && !scroll.d2d_target);
            const RECT damage = {1, 1, 7, 7};
            paint(custom.window, &damage);
            paint(scroll.window, &damage);
            paint(flat.window, &damage);
            CHECK(custom.d2d_target && custom.d2d_initialized &&
                  custom.d2d_generation != old && scroll.d2d_target &&
                  scroll.d2d_initialized);
            CHECK(!flat.d2d_target && !flat.d2d_initialized &&
                  flat.d2d_brushes.empty());

            CHECK(custom.finish_draw(D2DERR_RECREATE_TARGET, OK) ==
                  ErrorCode::WINDOW_OPERATION_FAILED);
            CHECK(!custom.d2d_target && custom.repaint);
            paint(custom.window, &damage);
            CHECK(custom.d2d_target && custom.d2d_initialized);
            return OK;
        }

        Backend& flat;
        Canvas& canvas;
        Native& native;
        Backend& scroll;
        Backend& content;
        std::uint32_t background = light_theme().background;
        bool after_theme = false;
    };

    void check_flat_window() {
        struct FlatPaint final : control_detail::ExtensionRequest {
            explicit FlatPaint(Panel& panel) noexcept
                : backend(*Backend::get(panel)) {}

            ErrorCode apply() noexcept override {
                CHECK(backend.background_only && !backend.native_paint &&
                      !backend.owner->d2d_factory);
                paint(backend.window);
                CHECK(!backend.owner->d2d_factory && !backend.d2d_target);
                return OK;
            }

            Backend& backend;
        };

        Panel panel;
        MainWindows window;
        CHECK(window.construct() == OK && panel.set_size({180, 70}) == OK &&
              window.attach(panel) == OK && window.show_inactive() == OK);
        FlatPaint request(panel);
        CHECK(Backend::run(Backend::get(panel), request) == OK);
        CHECK(window.destruct() == OK);
    }

    void check_window() {
        Canvas inner;
        Panel flat, content;
        Canvas canvas;
        Native native;
        ScrollView scroll;
        MainWindows window;
        CHECK(window.construct() == OK && window.set_size(480, 340) == OK);
        CHECK(flat.set_size({210, 85}) == OK &&
              flat.set_position({10, 10}) == OK);
        CHECK(flat.add_child(inner, {layout_pixels(35),
                                     layout_pixels(10),
                                     {},
                                     {},
                                     layout_pixels(55),
                                     layout_pixels(24)}) == OK);
        CHECK(flat.set_error(true) == OK);
        CHECK(canvas.set_size({120, 60}) == OK &&
              canvas.set_position({240, 10}) == OK);
        CHECK(native.set_size({100, 42}) == OK &&
              native.set_position({242, 75}) == OK &&
              native.set_error(true) == OK);
        CHECK(scroll.set_size({340, 152}) == OK &&
              scroll.set_position({10, 140}) == OK &&
              scroll.set_content_size({520, 560}) == OK &&
              scroll.set_vertical_scrollbar(true) == OK &&
              scroll.set_content(content) == OK);
        CHECK(window.attach(flat) == OK && window.attach(canvas) == OK &&
              window.attach(native) == OK && window.attach(scroll) == OK &&
              window.show() == OK);
        Inspect inspect(flat, canvas, native, scroll, content);
        CHECK(Backend::run(Backend::get(flat), inspect) == OK);

        auto theme = dark_theme();
        theme.background = 0x126ab3;
        CHECK(window.set_theme(theme) == OK);
        CHECK(scroll.set_scroll_offset({120, 240}) == OK);
        inspect.background = theme.background;
        inspect.after_theme = true;
        CHECK(Backend::run(Backend::get(flat), inspect) == OK);
        CHECK(window.close() == OK && window.destruct() == OK);
        std::puts(
            "HWND theme, clipping, scroll, custom draw, error and target "
            "recovery checks passed");
    }
}  // namespace

int main() {
    check_pixels_offscreen();
    check_flat_window();
    check_window();
}
