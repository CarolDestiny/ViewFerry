// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_DISPLAY_CHECK_TRACED_PROGRESS_HPP_
#define VIEW_FERRY_DISPLAY_CHECK_TRACED_PROGRESS_HPP_

#include <view_ferry/progress_bar.hpp>

#include "report.hpp"

struct ID2D1HwndRenderTarget;

namespace display_check {
    class TracedProgress final : public view_ferry::ProgressBar {
    public:
        using Install = bool (*)(void*) noexcept;

        TracedProgress(Trace& trace, Install install, void* context) noexcept
            : trace_(trace), install_(install), context_(context) {}

        bool hook(HWND window) noexcept;
        bool advance(unsigned value) noexcept;
        void set_phase(Phase phase) noexcept { phase_ = phase; }

    private:
        struct PaintAttempt {
            Time start;
            std::uint64_t progress = 0;
            unsigned segment = 0;
            Phase phase = Phase::IDLE;
            bool observed = false;
            bool failed = false;
        };

        view_ferry::ErrorCode on_observation_attached() noexcept override;
        void on_draw_error(view_ferry::ErrorCode) noexcept override;
        void record(const PaintAttempt& attempt, Time finished) noexcept;
        void begin_paint(HWND window, PaintAttempt& attempt) noexcept;
        bool install_painter(HWND window) noexcept;
        void restore_painter() noexcept;
        void mark_paint(PaintAttempt& attempt, std::uint64_t value) noexcept;

        static LRESULT CALLBACK progress_proc(HWND, UINT, WPARAM, LPARAM,
                                              UINT_PTR, DWORD_PTR) noexcept;
        static view_ferry::ErrorCode intercept_native_draw(
            view_ferry::Control&, ID2D1HwndRenderTarget&, const RECT&) noexcept;

        using Painter = view_ferry::ErrorCode (*)(view_ferry::Control&,
                                                  ID2D1HwndRenderTarget&,
                                                  const RECT&);
        Trace& trace_;
        Install install_;
        void* context_;
        Painter original_ = nullptr;
        PaintAttempt* attempt_ = nullptr;
        Phase phase_ = Phase::IDLE;
    };
}  // namespace display_check

#endif  // VIEW_FERRY_DISPLAY_CHECK_TRACED_PROGRESS_HPP_
