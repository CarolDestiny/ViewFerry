// SPDX-License-Identifier: Apache-2.0

#include "traced_progress.hpp"

// The built-in ProgressBar painter has no SDK callback. Keep access to that
// exact render boundary here so the rest of the tool uses public APIs.
#include "../../source/control/src/control_backend.hpp"

namespace display_check {
    using view_ferry::Control;
    using view_ferry::ErrorCode;
    using view_ferry::control_detail::Backend;
    using view_ferry::control_detail::ExtensionRequest;
    constexpr auto OK = ErrorCode::SUCCESS;

    bool TracedProgress::install_painter(HWND window) noexcept {
        auto* host = Backend::get(*this);
        if (!host || host->window != window || !host->native_paint) {
            return false;
        }
        original_ = host->native_paint;
        host->native_paint = intercept_native_draw;
        trace_.native_draw_callbacks = true;
        return true;
    }

    void TracedProgress::restore_painter() noexcept {
        Backend::get(*this)->native_paint = original_;
    }

    void TracedProgress::begin_paint(HWND, PaintAttempt&) noexcept {}

    ErrorCode TracedProgress::intercept_native_draw(
        Control& control, ID2D1HwndRenderTarget& target,
        const RECT& client) noexcept {
        auto& self = static_cast<TracedProgress&>(control);
        if (self.attempt_) {
            self.mark_paint(*self.attempt_, self.trace_.updates.load(
                                                std::memory_order_relaxed));
        }
        return self.original_(control, target, client);
    }

    bool TracedProgress::advance(unsigned value) noexcept {
        struct Update final : ExtensionRequest {
            Update(TracedProgress& progress, Trace& trace,
                   unsigned value) noexcept
                : progress_(progress), trace_(trace), value_(value) {}
            ErrorCode apply() noexcept override {
                // A detached request holds the route lock. Avoid reentering
                // the setter once the window has released this control.
                if (!Backend::get(progress_)->owner) {
                    return ErrorCode::WINDOW_CLOSING;
                }
                const auto result = progress_.set_value(value_);
                if (result == OK) {
                    ++trace_.updates;
                }
                return result;
            }
            TracedProgress& progress_;
            Trace& trace_;
            unsigned value_;
        } update(*this, trace_, value);
        return Backend::run(Backend::get(*this), update) == OK;
    }
}  // namespace display_check
