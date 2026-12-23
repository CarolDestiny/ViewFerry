// SPDX-License-Identifier: Apache-2.0

#include "../control_backend.hpp"

namespace {
    std::uint8_t color_component(float value) noexcept {
        if (value <= 0.0f) {
            return 0;
        }
        if (value >= 1.0f) {
            return 255;
        }
        return static_cast<std::uint8_t>(value * 255.0f + 0.5f);
    }

    std::uint32_t color_key(D2D1_COLOR_F color) noexcept {
        return static_cast<std::uint32_t>(color_component(color.r)) |
               (static_cast<std::uint32_t>(color_component(color.g)) << 8) |
               (static_cast<std::uint32_t>(color_component(color.b)) << 16) |
               (static_cast<std::uint32_t>(color_component(color.a)) << 24);
    }
}

namespace view_ferry {
    namespace control_detail {
        ErrorCode Backend::create_d2d_target(HWND hwnd, int width,
                                             int height) noexcept {
            if (!d2d_factory) {
                const auto result =
                    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                      IID_PPV_ARGS(&d2d_factory));
                if (FAILED(result)) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
            }
            if (d2d_target) {
                const auto current = d2d_target->GetPixelSize();
                if (current.width == static_cast<UINT32>(width) &&
                    current.height == static_cast<UINT32>(height)) {
                    return ErrorCode::SUCCESS;
                }
                const auto result = d2d_target->Resize(D2D1::SizeU(
                    static_cast<UINT32>(width), static_cast<UINT32>(height)));
                if (SUCCEEDED(result)) {
                    d2d_brushes.clear();
                    d2d_initialized = false;
                    ++d2d_generation;
                    return ErrorCode::SUCCESS;
                }
                d2d_target.Reset();
                d2d_brushes.clear();
                d2d_initialized = false;
            }
            const auto properties = D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                  D2D1_ALPHA_MODE_PREMULTIPLIED));
            const bool immediate = owner && owner->interactive_move;
            const auto hwnd_properties = D2D1::HwndRenderTargetProperties(
                hwnd, D2D1::SizeU(static_cast<UINT32>(width),
                                  static_cast<UINT32>(height)),
                immediate ? D2D1_PRESENT_OPTIONS_IMMEDIATELY
                          : D2D1_PRESENT_OPTIONS_NONE);
            const auto result = d2d_factory->CreateHwndRenderTarget(
                properties, hwnd_properties, d2d_target.GetAddressOf());
            if (FAILED(result)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            d2d_immediate = immediate;
            d2d_initialized = false;
            d2d_brushes.clear();
            ++d2d_generation;
            return ErrorCode::SUCCESS;
        }

        void Backend::release_d2d() noexcept {
            d2d_target.Reset();
            d2d_factory.Reset();
            d2d_immediate = false;
            d2d_initialized = false;
            d2d_brushes.clear();
            ++d2d_generation;
        }

        ErrorCode Backend::solid_brush(
            D2D1_COLOR_F color,
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>& result) noexcept {
            result.Reset();
            if (!d2d_target) {
                return ErrorCode::INVALID_STATE;
            }
            const auto key = color_key(color);
            const auto found = d2d_brushes.find(key);
            if (found != d2d_brushes.end()) {
                result = found->second;
                return ErrorCode::SUCCESS;
            }
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            if (FAILED(d2d_target->CreateSolidColorBrush(
                    color, brush.GetAddressOf()))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            try {
                d2d_brushes.emplace(key, brush);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            result = brush;
            return ErrorCode::SUCCESS;
        }

        ErrorCode Backend::fill_background(const RECT& client,
                                           D2D1_COLOR_F color) noexcept {
            if (client.right <= client.left || client.bottom <= client.top) {
                return ErrorCode::SUCCESS;
            }
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            const auto brush_result = solid_brush(color, brush);
            if (brush_result != ErrorCode::SUCCESS) {
                return brush_result;
            }
            d2d_target->FillRectangle(
                D2D1::RectF(static_cast<float>(client.left),
                            static_cast<float>(client.top),
                            static_cast<float>(client.right),
                            static_cast<float>(client.bottom)),
                brush.Get());
            return ErrorCode::SUCCESS;
        }

        void Backend::paint(HWND hwnd) noexcept {
            if (painting) {
                // A synchronous query can pump WM_PAINT inside on_draw.
                // Validate now, then request a fresh frame after EndPaint.
                ValidateRect(hwnd, nullptr);
                repaint = true;
                return;
            }
            painting = true;
            PAINTSTRUCT paint = {};
            const HDC dc = BeginPaint(hwnd, &paint);
            ErrorCode result = ErrorCode::WINDOW_OPERATION_FAILED;
            if (dc) {
                result = IsRectEmpty(&paint.rcPaint)
                             ? ErrorCode::SUCCESS
                             : render(hwnd, dc, paint.rcPaint);
                EndPaint(hwnd, &paint);
            }
            if (result != ErrorCode::SUCCESS) {
                control.on_draw_error(result);
            }
            painting = false;
            if (repaint) {
                repaint = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }

        ErrorCode Backend::render(HWND hwnd, HDC dc,
                                  const RECT& dirty) noexcept {
            RECT client = {};
            if (!GetClientRect(hwnd, &client)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            const int width = client.right;
            const int height = client.bottom;
            const bool immediate = owner && owner->interactive_move;
            if (d2d_target && d2d_immediate != immediate) {
                d2d_target.Reset();
            }
            const auto target_result = create_d2d_target(hwnd, width, height);
            if (target_result != ErrorCode::SUCCESS) {
                return target_result;
            }
            if (native_paint) {
                d2d_target->BeginDraw();
                // Initialize a new target once. Later frames clear only the
                // invalidated area and clip the control renderer to it.
                if (!d2d_initialized) {
                    d2d_target->Clear(D2D1::ColorF(D2D1::ColorF::White));
                }
                RECT clip = dirty;
                if (clip.left < client.left) clip.left = client.left;
                if (clip.top < client.top) clip.top = client.top;
                if (clip.right > client.right) clip.right = client.right;
                if (clip.bottom > client.bottom) clip.bottom = client.bottom;
                const auto clip_rect = D2D1::RectF(
                    static_cast<float>(clip.left), static_cast<float>(clip.top),
                    static_cast<float>(clip.right),
                    static_cast<float>(clip.bottom));
                if (clip.left < clip.right && clip.top < clip.bottom) {
                    if (d2d_initialized) {
                        const auto background = fill_background(
                            clip, D2D1::ColorF(D2D1::ColorF::White));
                        if (background != ErrorCode::SUCCESS) {
                            d2d_target->EndDraw();
                            return background;
                        }
                    }
                    d2d_target->PushAxisAlignedClip(
                        clip_rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                }
                const auto native_result =
                    native_paint(control, *d2d_target.Get(), client);
                if (clip.left < clip.right && clip.top < clip.bottom) {
                    d2d_target->PopAxisAlignedClip();
                }
                const auto draw_result = d2d_target->EndDraw();
                if (draw_result == D2DERR_RECREATE_TARGET) {
                    release_d2d();
                    // The next frame must recreate the target after a device
                    // loss or an interactive resize recovery.
                    repaint = true;
                }
                if (native_result != ErrorCode::SUCCESS) {
                    return native_result;
                }
                if (SUCCEEDED(draw_result)) {
                    d2d_initialized = true;
                    return ErrorCode::SUCCESS;
                }
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            DrawingSurface frame;
            ErrorCode result = ErrorCode::WINDOW_OPERATION_FAILED;
            try {
                result = frame.reset({width, height}, {255, 255, 255, 255});
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            control.on_draw(
                {{static_cast<int>(dirty.left), static_cast<int>(dirty.top)},
                 {static_cast<int>(dirty.right - dirty.left),
                  static_cast<int>(dirty.bottom - dirty.top)},
                 frame.context()});
            Microsoft::WRL::ComPtr<ID2D1Bitmap> bitmap;
            const auto bitmap_result = d2d_target->CreateBitmap(
                D2D1::SizeU(static_cast<UINT32>(width),
                            static_cast<UINT32>(height)),
                frame.pixels(), static_cast<UINT32>(width * 4),
                D2D1::BitmapProperties(D2D1::PixelFormat(
                    DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
                bitmap.GetAddressOf());
            if (FAILED(bitmap_result)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            d2d_target->BeginDraw();
            if (!d2d_initialized) {
                d2d_target->Clear(D2D1::ColorF(D2D1::ColorF::White));
            }
            RECT clip = dirty;
            if (clip.left < client.left) clip.left = client.left;
            if (clip.top < client.top) clip.top = client.top;
            if (clip.right > client.right) clip.right = client.right;
            if (clip.bottom > client.bottom) clip.bottom = client.bottom;
            const bool has_clip = clip.left < clip.right && clip.top < clip.bottom;
            if (has_clip) {
                d2d_target->PushAxisAlignedClip(
                    D2D1::RectF(static_cast<float>(clip.left),
                                static_cast<float>(clip.top),
                                static_cast<float>(clip.right),
                                static_cast<float>(clip.bottom)),
                    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            }
            d2d_target->DrawBitmap(bitmap.Get());
            if (has_clip) {
                d2d_target->PopAxisAlignedClip();
            }
            const auto draw_result = d2d_target->EndDraw();
            if (draw_result == D2DERR_RECREATE_TARGET) {
                release_d2d();
                repaint = true;
            }
            if (SUCCEEDED(draw_result)) {
                d2d_initialized = true;
                return ErrorCode::SUCCESS;
            }
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
    }  // namespace control_detail
}  // namespace view_ferry
