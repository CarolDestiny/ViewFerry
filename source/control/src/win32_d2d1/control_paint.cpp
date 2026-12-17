// SPDX-License-Identifier: Apache-2.0

#include "../control_backend.hpp"

namespace view_ferry {
    namespace control_detail {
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
            if (native_paint) {
                return native_paint(control, dc, client);
            }
            const int width = client.right;
            const int height = client.bottom;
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
            // Invalidation requests another frame, not cancellation of this
            // one. The paint DC clips the transfer to the update region.
            BITMAPINFO info = {};
            auto& header = info.bmiHeader;
            header.biSize = sizeof(header);
            header.biWidth = width;
            header.biHeight = -height;
            header.biPlanes = 1;
            header.biBitCount = 32;
            header.biCompression = BI_RGB;
            header.biSizeImage = static_cast<DWORD>(width * height * 4);
            return SetDIBitsToDevice(dc, 0, 0, width, height, 0, 0, 0, height,
                                     frame.pixels(), &info, DIB_RGB_COLORS)
                       ? ErrorCode::SUCCESS
                       : ErrorCode::WINDOW_OPERATION_FAILED;
        }
    }  // namespace control_detail
}  // namespace view_ferry
