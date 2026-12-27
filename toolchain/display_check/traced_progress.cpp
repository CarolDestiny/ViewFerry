// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

// The common controls header needs the declarations from windows.h.
#include <commctrl.h>

#include "traced_progress.hpp"

namespace display_check {
    using view_ferry::ErrorCode;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr UINT_PTR SUBCLASS_ID = 1;

    bool TracedProgress::hook(HWND window) noexcept {
        if (!window || !SetWindowSubclass(window, progress_proc, SUBCLASS_ID,
                                          reinterpret_cast<DWORD_PTR>(this))) {
            return false;
        }
        if (!install_painter(window)) {
            RemoveWindowSubclass(window, progress_proc, SUBCLASS_ID);
            return false;
        }
        return true;
    }

    ErrorCode TracedProgress::on_observation_attached() noexcept {
        const auto result = ProgressBar::on_observation_attached();
        if (result != OK) {
            return result;
        }
        return install_(context_) ? OK : ErrorCode::WINDOW_OPERATION_FAILED;
    }

    void TracedProgress::on_draw_error(ErrorCode) noexcept {
        ++trace_.draw_errors;
        if (attempt_) {
            attempt_->failed = true;
        }
    }

    void TracedProgress::mark_paint(PaintAttempt& attempt,
                                    std::uint64_t value) noexcept {
        attempt.start = Clock::now();
        attempt.segment = trace_.segment;
        attempt.progress = value;
        attempt.phase = phase_;
        attempt.observed = true;
    }

    LRESULT CALLBACK TracedProgress::progress_proc(HWND window, UINT msg,
                                                   WPARAM w, LPARAM l,
                                                   UINT_PTR id,
                                                   DWORD_PTR data) noexcept {
        auto& self = *reinterpret_cast<TracedProgress*>(data);
        if (msg == WM_NCDESTROY) {
            self.restore_painter();
            RemoveWindowSubclass(window, progress_proc, id);
        }
        if (msg != WM_PAINT || self.attempt_) {
            return DefSubclassProc(window, msg, w, l);
        }
        PaintAttempt attempt;
        self.attempt_ = &attempt;
        self.begin_paint(window, attempt);
        const auto result = DefSubclassProc(window, msg, w, l);
        const auto finished = Clock::now();
        self.attempt_ = nullptr;
        if (attempt.observed && !attempt.failed) {
            self.record(attempt, finished);
        }
        return result;
    }

    void TracedProgress::record(const PaintAttempt& attempt,
                                Time finished) noexcept {
        if (attempt.progress != trace_.last_painted_update) {
            trace_.last_painted_update = attempt.progress;
            ++trace_.painted_updates;
        }
        if (trace_.paint_count < trace_.paints.size()) {
            trace_.paints[trace_.paint_count++] = {
                attempt.start, finished, attempt.progress, attempt.segment,
                attempt.phase};
        } else {
            ++trace_.discarded_paints;
        }
    }
}  // namespace display_check
