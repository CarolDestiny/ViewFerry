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
                repaint_deferred = true;
                return;
            }
            painting = true;
            repaint = false;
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
                report_draw_error(result);
            }
            painting = false;
            if (repaint_deferred) {
                repaint_deferred = false;
                repaint = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (repaint) {
                // A user callback invalidated again; queue one coalesced frame.
                repaint = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }

        void Backend::report_draw_error(ErrorCode error) noexcept {
            try {
                control.on_draw_error(error);
            } catch (...) {
                // User exceptions must not cross the Win32 callback boundary.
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
            if (width <= 0 || height <= 0 ||
                width > MAX_DRAWING_PIXELS / height) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            DrawingSurface frame;
            const auto result =
                frame.reset({width, height}, {255, 255, 255, 255});
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            try {
                control.on_draw({{static_cast<int>(dirty.left),
                                  static_cast<int>(dirty.top)},
                                 {static_cast<int>(dirty.right - dirty.left),
                                  static_cast<int>(dirty.bottom - dirty.top)},
                                 frame.context()});
            } catch (...) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            if (repaint_deferred) {
                return ErrorCode::SUCCESS;
            }
            // No native rasterization or scaling. The paint DC clips to the
            // update region, even if it is not a single rectangle.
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
