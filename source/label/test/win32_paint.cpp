// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstdlib>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>

#include "control_backend.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    using Microsoft::WRL::ComPtr;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr std::uint32_t ORIGINAL_BACKGROUND = 0x24568a;
    constexpr std::uint32_t NEXT_BACKGROUND = 0x382610;
    constexpr std::uint32_t NEXT_MUTED = 0xe7a15e;

    struct Surface {
        static constexpr int WIDTH = 32;
        static constexpr int HEIGHT = 24;
        HDC dc = CreateCompatibleDC(nullptr);
        HBITMAP bitmap = nullptr;
        HGDIOBJ previous = nullptr;
        const std::uint32_t* pixels = nullptr;

        Surface() noexcept {
            if (dc) {
                BITMAPINFO info{};
                info.bmiHeader.biSize = sizeof(info.bmiHeader);
                info.bmiHeader.biWidth = WIDTH;
                info.bmiHeader.biHeight = -HEIGHT;
                info.bmiHeader.biPlanes = 1;
                info.bmiHeader.biBitCount = 32;
                info.bmiHeader.biCompression = BI_RGB;
                void* memory = nullptr;
                bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &memory,
                                          nullptr, 0);
                if (bitmap) {
                    previous = SelectObject(dc, bitmap);
                    pixels = static_cast<std::uint32_t*>(memory);
                }
            }
        }

        ~Surface() noexcept {
            if (previous && previous != HGDI_ERROR) {
                SelectObject(dc, previous);
            }
            if (bitmap) {
                DeleteObject(bitmap);
            }
            if (dc) {
                DeleteDC(dc);
            }
        }

        std::uint32_t pixel(int x, int y) const noexcept {
            return pixels[y * WIDTH + x];
        }
    };

    void check_opaque_clipped_clear() {
        // Pixel readback from the inactive desktop's HWND targets can fail.
        // Check the same clip and clear commands against a private bitmap DC.
        Surface surface;
        VF_CHECK(surface.previous && surface.previous != HGDI_ERROR &&
                 surface.pixels);
        ComPtr<ID2D1Factory> factory;
        VF_CHECK(SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                             factory.GetAddressOf())));
        const auto properties = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                              D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.f, 96.f);
        ComPtr<ID2D1DCRenderTarget> target;
        VF_CHECK(SUCCEEDED(
            factory->CreateDCRenderTarget(&properties, target.GetAddressOf())));
        const RECT full{0, 0, Surface::WIDTH, Surface::HEIGHT};
        VF_CHECK(SUCCEEDED(target->BindDC(surface.dc, &full)));

        target->BeginDraw();
        target->Clear(D2D1::ColorF(ORIGINAL_BACKGROUND));
        VF_CHECK(SUCCEEDED(target->EndDraw()));

        target->BeginDraw();
        target->PushAxisAlignedClip(D2D1::RectF(5, 4, 20, 15),
                                    D2D1_ANTIALIAS_MODE_ALIASED);
        target->Clear(D2D1::ColorF(NEXT_BACKGROUND));
        target->PopAxisAlignedClip();
        VF_CHECK(SUCCEEDED(target->EndDraw()));
        VF_CHECK(GdiFlush());
        for (int y = 0; y < Surface::HEIGHT; ++y) {
            for (int x = 0; x < Surface::WIDTH; ++x) {
                const bool damaged = x >= 5 && x < 20 && y >= 4 && y < 15;
                const auto rgb =
                    damaged ? NEXT_BACKGROUND : ORIGINAL_BACKGROUND;
                VF_CHECK(surface.pixel(x, y) == (0xff000000u | rgb));
            }
        }
    }

    struct PaintProbe final : control_detail::ExtensionRequest {
        explicit PaintProbe(Label& label) noexcept
            : backend(*Backend::get(label)) {}

        ErrorCode apply() noexcept override {
            const auto hwnd = backend.window;
            const auto generation = backend.d2d_generation;
            if (dpi) {
                RECT proposed{};
                VF_CHECK(GetWindowRect(hwnd, &proposed));
                SendMessageW(hwnd, WM_DPICHANGED, MAKELPARAM(144, 144),
                             reinterpret_cast<LPARAM>(&proposed));
                VF_CHECK(!backend.d2d_target);
            }
            VF_CHECK(backend.native_paint && !backend.background_only);
            RECT damage{3, 4, 29, 23};
            if (partial) {
                VF_CHECK(ValidateRect(hwnd, nullptr));
                VF_CHECK(InvalidateRect(hwnd, &damage, FALSE));
                RECT update{};
                VF_CHECK(GetUpdateRect(hwnd, &update, FALSE) &&
                         EqualRect(&update, &damage));
                VF_CHECK(UpdateWindow(hwnd));
                VF_CHECK(!GetUpdateRect(hwnd, nullptr, FALSE));
            } else {
                VF_CHECK(
                    RedrawWindow(hwnd, nullptr, nullptr,
                                 RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE));
            }
            VF_CHECK(backend.d2d_initialized && backend.d2d_target);
            if (dpi) {
                VF_CHECK(backend.d2d_generation > generation);
            }
            const auto background = backend.theme.background;
            VF_CHECK(backend.d2d_brushes.count(key(background)) == 0);
            if (text) {
                VF_CHECK(backend.d2d_brushes.count(key(expected_text)) == 1);
            } else {
                VF_CHECK(backend.d2d_brushes.empty());
            }
            return OK;
        }

        static std::uint32_t key(std::uint32_t color) noexcept {
            return 0xff000000u | ((color >> 16) & 0xffu) | (color & 0xff00u) |
                   ((color & 0xffu) << 16);
        }

        Backend& backend;
        bool partial = false;
        bool dpi = false;
        bool text = false;
        std::uint32_t expected_text = 0;
    };

    void check_label_paints() {
        Label label;
        MainWindows window;
        auto theme = light_theme();
        theme.background = ORIGINAL_BACKGROUND;
        VF_CHECK(label.set_size({160, 44}) == OK && window.construct() == OK &&
                 window.set_size(220, 96) == OK &&
                 window.set_theme(theme) == OK && window.attach(label) == OK &&
                 window.show_inactive() == OK);
        auto* backend = Backend::get(label);
        VF_CHECK(backend != nullptr);
        PaintProbe probe(label);
        VF_CHECK(Backend::run(backend, probe) == OK);

        // Exercise a text draw on the existing target with partial damage.
        VF_CHECK(label.set_text("Label repaint") == OK);
        probe.partial = true;
        probe.text = true;
        probe.expected_text = theme.text;
        VF_CHECK(Backend::run(backend, probe) == OK);

        theme.background = NEXT_BACKGROUND;
        theme.muted = NEXT_MUTED;
        VF_CHECK(window.set_theme(theme) == OK &&
                 label.set_style(LabelStyle::MUTED) == OK);
        probe.expected_text = theme.muted;
        VF_CHECK(Backend::run(backend, probe) == OK);

        // The first draw after DPI invalidation recreates the target.
        probe.dpi = true;
        VF_CHECK(Backend::run(backend, probe) == OK);
        VF_CHECK(window.destruct() == OK);
    }
}  // namespace

int main() {
    check_opaque_clipped_clear();
    check_label_paints();
}
