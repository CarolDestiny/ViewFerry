// SPDX-License-Identifier: Apache-2.0

#include "../control_backend.hpp"
#include "control_background.hpp"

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
}  // namespace

namespace view_ferry {
    namespace control_detail {
        ErrorCode Backend::create_d2d_target(HWND hwnd, int width,
                                             int height) noexcept {
            if (!owner) {
                return ErrorCode::INVALID_STATE;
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
            auto& factory = owner->d2d_factory;
            if (!factory) {
                Microsoft::WRL::ComPtr<ID2D1Factory> created;
                const auto result =
                    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                      IID_PPV_ARGS(created.GetAddressOf()));
                if (FAILED(result)) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                // Preserve a factory already published by a nested paint.
                if (!factory) {
                    factory.Swap(created);
                }
            }
            // Coordinates already come from the HWND client space. One D2D
            // unit must map to one input unit, including in DPI-aware hosts.
            const auto properties = D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                  D2D1_ALPHA_MODE_PREMULTIPLIED),
                96.0f, 96.0f);
            const bool immediate = owner && owner->interactive_move;
            const auto hwnd_properties = D2D1::HwndRenderTargetProperties(
                hwnd,
                D2D1::SizeU(static_cast<UINT32>(width),
                            static_cast<UINT32>(height)),
                // Dirty clips depend on the previous frame in both modes.
                static_cast<D2D1_PRESENT_OPTIONS>(
                    D2D1_PRESENT_OPTIONS_RETAIN_CONTENTS |
                    (immediate ? D2D1_PRESENT_OPTIONS_IMMEDIATELY
                               : D2D1_PRESENT_OPTIONS_NONE)));
            Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> target;
            const auto result = factory->CreateHwndRenderTarget(
                properties, hwnd_properties, target.GetAddressOf());
            if (FAILED(result)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            d2d_target.Swap(target);
            d2d_immediate = immediate;
            d2d_initialized = false;
            d2d_brushes.clear();
            ++d2d_generation;
            return ErrorCode::SUCCESS;
        }

        void Backend::release_d2d() noexcept {
            // A DPI message can arrive while a draw callback pumps messages.
            if (painting) {
                d2d_reset_pending = true;
                repaint = true;
                return;
            }
            d2d_reset_pending = false;
            d2d_brushes.clear();
            d2d_custom_state.Reset();
            d2d_target.Reset();
            d2d_immediate = false;
            d2d_initialized = false;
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
                if (IsRectEmpty(&paint.rcPaint)) {
                    result = ErrorCode::SUCCESS;
                } else if (background_only && !native_paint) {
                    result = paint_flat_background(dc, paint.rcPaint,
                                                   theme.background);
                } else {
                    result = render(hwnd, paint.rcPaint);
                }
                EndPaint(hwnd, &paint);
            }
            if (result != ErrorCode::SUCCESS) {
                control.on_draw_error(result);
            }
            painting = false;
            if (d2d_reset_pending) {
                release_d2d();
            }
            if (repaint) {
                repaint = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }

        ErrorCode Backend::finish_draw(HRESULT status,
                                       ErrorCode result) noexcept {
            if (status == D2DERR_RECREATE_TARGET) {
                release_d2d();
                repaint = true;
            }
            d2d_initialized = SUCCEEDED(status) && result == ErrorCode::SUCCESS;
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            return SUCCEEDED(status) ? ErrorCode::SUCCESS
                                     : ErrorCode::WINDOW_OPERATION_FAILED;
        }

        ErrorCode Backend::render(HWND hwnd, const RECT& dirty) noexcept {
            RECT client = {};
            if (!GetClientRect(hwnd, &client)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            RECT clip = {};
            if (!IntersectRect(&clip, &client, &dirty)) {
                return ErrorCode::SUCCESS;
            }
            const int width = client.right;
            const int height = client.bottom;
            const bool immediate = owner && owner->interactive_move;
            if (d2d_target && d2d_immediate != immediate) {
                d2d_target.Reset();
                d2d_brushes.clear();
                d2d_initialized = false;
            }
            auto result = create_d2d_target(hwnd, width, height);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            // Recreated and resized targets have no valid pixels outside the
            // damage rectangle. Restore the entire client on the first draw.
            if (!d2d_initialized) {
                clip = client;
            }

            Microsoft::WRL::ComPtr<ID2D1Bitmap> bitmap;
            if (!native_paint && !background_only) {
                DrawingSurface frame;
                result = frame.reset(
                    {width, height},
                    {static_cast<std::uint8_t>(theme.background >> 16),
                     static_cast<std::uint8_t>(theme.background >> 8),
                     static_cast<std::uint8_t>(theme.background), 255});
                if (result != ErrorCode::SUCCESS) {
                    return result;
                }
                control.on_draw(
                    {{static_cast<int>(clip.left), static_cast<int>(clip.top)},
                     {static_cast<int>(clip.right - clip.left),
                      static_cast<int>(clip.bottom - clip.top)},
                     frame.context()});
                const auto status = d2d_target->CreateBitmap(
                    D2D1::SizeU(static_cast<UINT32>(width),
                                static_cast<UINT32>(height)),
                    frame.pixels(), static_cast<UINT32>(width * 4),
                    D2D1::BitmapProperties(
                        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                          D2D1_ALPHA_MODE_PREMULTIPLIED)),
                    bitmap.GetAddressOf());
                if (FAILED(status)) {
                    return finish_draw(status,
                                       ErrorCode::WINDOW_OPERATION_FAILED);
                }
            }

            // A custom draw may pump theme or validation changes. Use the
            // same frame's appearance below and let those updates repaint.
            const bool draw_error =
                has_error && native_paint && width > 2 && height > 2;
            const auto error_color = theme.error;
            const auto error_radius = theme.radius;
            d2d_target->BeginDraw();
            d2d_target->PushAxisAlignedClip(
                D2D1::RectF(static_cast<float>(clip.left),
                            static_cast<float>(clip.top),
                            static_cast<float>(clip.right),
                            static_cast<float>(clip.bottom)),
                D2D1_ANTIALIAS_MODE_ALIASED);
            d2d_target->Clear(D2D1::ColorF(theme.background));
            if (native_paint) {
                result = native_paint(control, *d2d_target.Get(), client);
            } else if (bitmap) {
                d2d_target->DrawBitmap(bitmap.Get());
            }
            if (draw_error && result == ErrorCode::SUCCESS) {
                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
                result = solid_brush(D2D1::ColorF(error_color), brush);
                if (result == ErrorCode::SUCCESS) {
                    const auto bounds =
                        D2D1::RectF(1, 1, width - 1.0f, height - 1.0f);
                    d2d_target->DrawRoundedRectangle(
                        D2D1::RoundedRect(bounds, error_radius, error_radius),
                        brush.Get(), 2);
                }
            }
            d2d_target->PopAxisAlignedClip();
            return finish_draw(d2d_target->EndDraw(), result);
        }
    }  // namespace control_detail
}  // namespace view_ferry
