// SPDX-License-Identifier: Apache-2.0

#include "traced_progress.hpp"

namespace display_check {
    using view_ferry::ErrorCode;

    bool TracedProgress::install_painter(HWND) noexcept { return true; }

    void TracedProgress::restore_painter() noexcept {}

    void TracedProgress::begin_paint(HWND window,
                                     PaintAttempt& attempt) noexcept {
        if (!GetUpdateRect(window, nullptr, FALSE)) {
            return;
        }
        // The public getter can pump the owner queue. Take the timestamp after
        // that query and disregard an invalidation already handled meanwhile.
        unsigned current = 0;
        if (value(current) == ErrorCode::SUCCESS &&
            GetUpdateRect(window, nullptr, FALSE)) {
            mark_paint(attempt, current);
        }
    }

    bool TracedProgress::advance(unsigned value) noexcept {
        if (set_value(value) != ErrorCode::SUCCESS) {
            return false;
        }
        ++trace_.updates;
        return true;
    }
}  // namespace display_check
