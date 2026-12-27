// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_DISPLAY_CHECK_REPORT_HPP_
#define VIEW_FERRY_DISPLAY_CHECK_REPORT_HPP_

#include <windows.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>

namespace display_check {
    using Clock = std::chrono::steady_clock;
    using Time = Clock::time_point;
    constexpr std::size_t MAX_PAINTS = 18000;
    constexpr std::size_t MAX_EVENTS = 96;

    enum class Phase : unsigned { IDLE, MOVE, RESIZE, UNCLASSIFIED };

    struct WindowSample {
        UINT dpi = 0;
        LONG width = 0;
        LONG height = 0;
        HMONITOR monitor = nullptr;
        wchar_t device[CCHDEVICENAME] = {};
    };

    struct PaintSample {
        Time start;
        Time finish;
        std::uint64_t progress = 0;
        unsigned segment = 0;
        Phase phase = Phase::IDLE;
    };

    struct Drag {
        int first_value = 0;
        int final_value = 0;
        unsigned outside_moves = 0;
        unsigned outside_edits = 0;
        bool captured = false;
        bool outside_release = false;
        bool captured_at_release = false;
        bool released = false;
        bool cancelled = false;

        bool passed() const noexcept {
            return captured && outside_moves && outside_edits &&
                   outside_release && captured_at_release && released &&
                   !cancelled;
        }
    };

    struct Motion {
        Time start;
        Time finish;
        WindowSample before;
        WindowSample after;
        std::uint64_t updates = 0;
        std::uint64_t painted_updates = 0;
        Phase phase = Phase::UNCLASSIFIED;
    };

    struct DpiChange {
        WindowSample before;
        WindowSample after;
        UINT event_x = 0;
        UINT event_y = 0;
        RECT suggested = {};
    };

    // The report reads after both threads join. In an SDK build, updates is
    // also incremented by the worker after a public setter returns.
    struct Trace {
        std::array<PaintSample, MAX_PAINTS> paints;
        std::array<Drag, MAX_EVENTS> drags;
        std::array<Motion, MAX_EVENTS> motions;
        std::array<DpiChange, MAX_EVENTS> dpi_changes;
        std::size_t paint_count = 0;
        std::size_t drag_count = 0;
        std::size_t motion_count = 0;
        std::size_t dpi_count = 0;
        unsigned discarded_paints = 0;
        unsigned discarded_events = 0;
        unsigned draw_errors = 0;
        unsigned monitor_count = 0;
        unsigned segment = 0;
        std::atomic<std::uint64_t> updates{0};
        std::uint64_t painted_updates = 0;
        std::uint64_t last_painted_update = 0;
        WindowSample first;
        WindowSample last;
        WindowSample smoke_monitor_before;
        WindowSample smoke_monitor_after;
        bool smoke_monitor_attempted = false;
        bool per_monitor_v2 = false;
        bool native_draw_callbacks = false;
        bool smoke = false;
    };

    std::string make_report(const Trace& trace);
    bool check_smoke(const Trace& trace) noexcept;
}  // namespace display_check

#endif  // VIEW_FERRY_DISPLAY_CHECK_REPORT_HPP_
