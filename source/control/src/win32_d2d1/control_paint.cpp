// SPDX-License-Identifier: Apache-2.0

#include "../control_backend.hpp"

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
                const auto result = d2d_target->Resize(D2D1::SizeU(
                    static_cast<UINT32>(width), static_cast<UINT32>(height)));
                if (SUCCEEDED(result)) {
                    return ErrorCode::SUCCESS;
                }
                d2d_target = nullptr;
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
            return ErrorCode::SUCCESS;
        }

        void Backend::release_d2d() noexcept {
            d2d_target.Reset();
            d2d_factory.Reset();
            d2d_immediate = false;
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
                // Native controls draw shapes rather than an opaque rectangle.
                // Clear the full target so dirty-region repaints cannot leave
                // stale pixels or black corners around rounded geometry.
                d2d_target->Clear(D2D1::ColorF(D2D1::ColorF::White));
                const auto native_result =
                    native_paint(control, *d2d_target.Get(), client);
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
                return SUCCEEDED(draw_result)
                           ? ErrorCode::SUCCESS
                           : ErrorCode::WINDOW_OPERATION_FAILED;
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
            d2d_target->DrawBitmap(bitmap.Get());
            const auto draw_result = d2d_target->EndDraw();
            if (draw_result == D2DERR_RECREATE_TARGET) {
                release_d2d();
                repaint = true;
            }
            return SUCCEEDED(draw_result) ? ErrorCode::SUCCESS
                                          : ErrorCode::WINDOW_OPERATION_FAILED;
        }
    }  // namespace control_detail
}  // namespace view_ferry
