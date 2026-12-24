// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/image.hpp>
#include <view_ferry/main_windows.hpp>

#include "../src/control_backend.hpp"

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Canvas final : Control {
        bool reset_in_draw = false;
        bool deferred = false;
        std::uint64_t previous_generation = 0;
        int draws = 0;
        bool full = false;
        void on_draw(const ControlDrawEvent& event) noexcept override {
            ++draws;
            full = event.size.width == 80 && event.size.height == 40;
            if (reset_in_draw) {
                reset_in_draw = false;
                auto& host = *Backend::get(*this);
                previous_generation = host.d2d_generation;
                RECT proposed = {};
                GetWindowRect(host.window, &proposed);
                SendMessageW(host.window, WM_DPICHANGED, MAKELPARAM(144, 144),
                             reinterpret_cast<LPARAM>(&proposed));
                deferred = host.d2d_reset_pending && host.d2d_target &&
                           host.d2d_generation == previous_generation;
            }
            event.context.fill_rect(event.context.bounds(), {25, 80, 220, 255});
        }
    };

    struct Recovery final : control_detail::ExtensionRequest {
        Recovery(Control& control, Canvas* canvas) noexcept
            : host(*Backend::get(control)), canvas(canvas) {}

        Backend& host;
        Canvas* canvas;
        int failed_line = 0;

        bool pixel() const noexcept {
            HDC dc = GetDC(host.window);
            if (!dc) {
                return false;
            }
            const auto outside = GetPixel(dc, 48, 20);
            ReleaseDC(host.window, dc);
            return outside == RGB(25, 80, 220);
        }

        ErrorCode apply() noexcept override {
            const RECT small = {1, 1, 6, 6};
            HWND child = host.window;
            for (int i = 0; i < 12; ++i) {
                // Exercise the same completion path as a failed EndDraw.
                if (host.finish_draw(D2DERR_RECREATE_TARGET, OK) !=
                        ErrorCode::WINDOW_OPERATION_FAILED ||
                    host.d2d_target || !host.d2d_brushes.empty() ||
                    !host.repaint || host.d2d_initialized) {
                    failed_line = __LINE__;
                    return ErrorCode::INVALID_STATE;
                }
                host.repaint = false;
                host.owner->interactive_move = (i % 2) != 0;
                ValidateRect(child, nullptr);
                InvalidateRect(child, &small, FALSE);
                UpdateWindow(child);
                if (!host.d2d_initialized || !pixel() ||
                    (canvas && !canvas->full)) {
                    failed_line = __LINE__;
                    return ErrorCode::INVALID_STATE;
                }
                const auto generation = host.d2d_generation;
                InvalidateRect(child, &small, FALSE);
                UpdateWindow(child);
                if (!pixel() || host.d2d_generation != generation ||
                    (canvas && canvas->full)) {
                    failed_line = __LINE__;
                    return ErrorCode::INVALID_STATE;
                }
            }
            host.owner->interactive_move = false;
            if (canvas) {
                const int before = canvas->draws;
                canvas->reset_in_draw = true;
                InvalidateRect(child, nullptr, FALSE);
                UpdateWindow(child);
                // UpdateWindow may already have dispatched the follow-up
                // paint. Do not require a specific intermediate queue state.
                UpdateWindow(child);
                if (!canvas->deferred || canvas->draws < before + 2 ||
                    host.d2d_generation == canvas->previous_generation ||
                    host.d2d_reset_pending || !host.d2d_initialized ||
                    !pixel()) {
                    std::fprintf(
                        stderr,
                        "deferred=%d draws=%d generation=%llu -> %llu "
                        "pending=%d ready=%d\n",
                        canvas->deferred, canvas->draws - before,
                        static_cast<unsigned long long>(
                            canvas->previous_generation),
                        static_cast<unsigned long long>(host.d2d_generation),
                        host.d2d_reset_pending, host.d2d_initialized);
                    failed_line = __LINE__;
                    return ErrorCode::INVALID_STATE;
                }
            }
            return OK;
        }
    };

    bool exercise(Control& control, Canvas* canvas) {
        MainWindows window;
        if (window.construct() != OK || window.set_size(240, 120) != OK ||
            control.set_size({80, 40}) != OK || window.attach(control) != OK ||
            window.show() != OK) {
            return false;
        }
        Recovery request(control, canvas);
        if (Backend::run(Backend::get(control), request) != OK) {
            std::fprintf(stderr, "Recovery check failed on line %d\n",
                         request.failed_line);
            return false;
        }
        return window.close() == OK && window.destruct() == OK;
    }
}  // namespace

int main() {
    view_ferry::Image image;
    Canvas canvas;
    return image.set_pixels({1, 1}, {220, 80, 25, 255}) == OK &&
                   exercise(image, nullptr) && exercise(canvas, &canvas)
               ? 0
               : 1;
}
