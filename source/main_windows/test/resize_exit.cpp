// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>

#include "../../control/src/control_backend.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr RECT PATCH = {1, 1, 8, 6};

    bool invalid_rect(HWND hwnd, const RECT& expected) noexcept {
        RECT dirty = {};
        return GetUpdateRect(hwnd, &dirty, FALSE) &&
               EqualRect(&dirty, &expected);
    }

    void paint(HWND hwnd, const RECT* dirty = nullptr) noexcept {
        VF_CHECK(InvalidateRect(hwnd, dirty, FALSE));
        VF_CHECK(UpdateWindow(hwnd));
    }

    void paint_pending(HWND hwnd) noexcept {
        VF_CHECK(RedrawWindow(hwnd, nullptr, nullptr,
                              RDW_UPDATENOW | RDW_ALLCHILDREN));
    }

    struct Canvas final : Control {
        RECT last_damage = {};
        std::uint32_t background = 0;
        bool reset_dpi = false;
        bool reset_deferred = false;

        void on_draw(const ControlDrawEvent& event) noexcept override {
            last_damage = {event.origin.x, event.origin.y,
                           event.origin.x + event.size.width,
                           event.origin.y + event.size.height};
            auto& backend = *Backend::get(*this);
            background = backend.theme.background;
            if (reset_dpi) {
                reset_dpi = false;
                const auto root = GetAncestor(backend.window, GA_ROOT);
                const auto generation = backend.d2d_generation;
                auto* target = backend.d2d_target.Get();
                RECT proposed = {};
                VF_CHECK(GetWindowRect(root, &proposed));
                SendMessageW(root, WM_DPICHANGED, MAKELPARAM(144, 144),
                             reinterpret_cast<LPARAM>(&proposed));
                reset_deferred = backend.d2d_reset_pending && target &&
                                 backend.d2d_target.Get() == target &&
                                 backend.d2d_generation == generation;
            }
            VF_CHECK(event.context.fill_rect(event.context.bounds(),
                                             {25, 80, 220, 255}) == OK);
        }

        void on_draw_error(ErrorCode status) noexcept override {
            std::fprintf(stderr, "Paint error %u\n",
                         static_cast<unsigned>(status));
            std::_Exit(1);
        }

        bool full() const noexcept {
            RECT client = {};
            return GetClientRect(Backend::get(*this)->window, &client) &&
                   EqualRect(&last_damage, &client);
        }
    };

    struct ResizeExit final : control_detail::ExtensionRequest {
        ResizeExit(Canvas& resized, Canvas& settled) noexcept
            : resized(resized), settled(settled) {}

        ErrorCode apply() noexcept override {
            auto& responsive = *Backend::get(resized);
            auto& fixed = *Backend::get(settled);
            const auto root = GetAncestor(responsive.window, GA_ROOT);
            if (after_theme) {
                check_recovery(root, responsive, fixed);
                return OK;
            }

            paint(responsive.window);
            paint(fixed.window);
            VF_CHECK(responsive.d2d_initialized && fixed.d2d_initialized);
            const auto old_width = responsive.size.width;
            RECT outer = {};
            VF_CHECK(GetWindowRect(root, &outer));

            SendMessageW(root, WM_ENTERSIZEMOVE, 0, 0);
            VF_CHECK(responsive.owner->interactive_move);
            // A real size change synchronously reflows the stretched child.
            VF_CHECK(SetWindowPos(root, nullptr, 0, 0,
                                  outer.right - outer.left + 64,
                                  outer.bottom - outer.top,
                                  SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
            VF_CHECK(responsive.size.width == old_width + 64);
            RECT native = {};
            VF_CHECK(GetClientRect(responsive.window, &native) &&
                     native.right - native.left == responsive.size.width);
            paint_pending(root);
            VF_CHECK(resized.full() && responsive.d2d_immediate);
            paint(fixed.window, &PATCH);
            VF_CHECK(fixed.d2d_immediate);
            VF_CHECK(!GetUpdateRect(fixed.window, nullptr, FALSE));

            const auto resized_generation = responsive.d2d_generation;
            const auto fixed_generation = fixed.d2d_generation;
            VF_CHECK(InvalidateRect(responsive.window, &PATCH, FALSE));
            VF_CHECK(invalid_rect(responsive.window, PATCH));
            SendMessageW(root, WM_EXITSIZEMOVE, 0, 0);
            VF_CHECK(!responsive.owner->interactive_move);
            VF_CHECK(invalid_rect(responsive.window, PATCH));
            VF_CHECK(!GetUpdateRect(fixed.window, nullptr, FALSE));

            VF_CHECK(UpdateWindow(responsive.window));
            VF_CHECK(!responsive.d2d_immediate && responsive.d2d_initialized &&
                     resized.full() &&
                     responsive.d2d_generation != resized_generation);
            VF_CHECK(fixed.d2d_immediate &&
                     fixed.d2d_generation == fixed_generation);

            const auto normal_generation = responsive.d2d_generation;
            paint(responsive.window, &PATCH);
            VF_CHECK(EqualRect(&resized.last_damage, &PATCH) &&
                     responsive.d2d_generation == normal_generation);
            return OK;
        }

        void check_recovery(HWND root, Backend& responsive,
                            Backend& fixed) noexcept {
            paint_pending(root);
            VF_CHECK(resized.background == dark_theme().background &&
                     settled.background == dark_theme().background &&
                     !responsive.d2d_immediate && !fixed.d2d_immediate);

            SendMessageW(root, WM_ENTERSIZEMOVE, 0, 0);
            resized.reset_dpi = true;
            paint(responsive.window, &PATCH);
            VF_CHECK(resized.reset_deferred);
            // The DPI request made during drawing must survive both EndPaint
            // and the exit from interactive mode.
            SendMessageW(root, WM_EXITSIZEMOVE, 0, 0);
            paint_pending(root);
            VF_CHECK(!responsive.d2d_immediate && !fixed.d2d_immediate &&
                     responsive.d2d_initialized && fixed.d2d_initialized &&
                     !responsive.d2d_reset_pending && resized.full() &&
                     settled.full());
        }

        Canvas& resized;
        Canvas& settled;
        bool after_theme = false;
    };

    void verify() {
        Canvas resized, settled;
        MainWindows window;
        VF_CHECK(window.construct() == OK && window.set_size(384, 170) == OK);
        VF_CHECK(window.attach(resized) == OK);
        VF_CHECK(window.set_layout(resized, {layout_pixels(12),
                                             layout_pixels(12),
                                             layout_pixels(12),
                                             {},
                                             layout_stretch(),
                                             layout_pixels(40)}) == OK);
        VF_CHECK(settled.set_position({12, 75}) == OK &&
                 settled.set_size({120, 32}) == OK &&
                 window.attach(settled) == OK && window.show() == OK);

        ResizeExit test(resized, settled);
        VF_CHECK(Backend::run(Backend::get(resized), test) == OK);
        test.after_theme = true;
        VF_CHECK(window.set_theme(dark_theme()) == OK);
        VF_CHECK(Backend::run(Backend::get(resized), test) == OK);
        VF_CHECK(window.close() == OK && window.destruct() == OK);
    }

    // Manual timings. No test outcome depends on wall-clock duration.
    constexpr int ROWS = 8;
    constexpr int UPDATED = 4;
    constexpr int WARMUPS = 4;
    constexpr int SAMPLES = 24;

    struct MeasureExit final : control_detail::ExtensionRequest {
        std::array<Backend*, ROWS> bars = {};

        ErrorCode apply() noexcept override {
            using Clock = std::chrono::steady_clock;
            const auto root = GetAncestor(bars[0]->window, GA_ROOT);
            int invalidated = 0;
            int rebuilt = 0;
            int rebuilt_on_next_paint = 0;
            std::array<double, SAMPLES> times = {};
            paint_pending(root);
            for (int sample = -WARMUPS; sample < SAMPLES; ++sample) {
                SendMessageW(root, WM_ENTERSIZEMOVE, 0, 0);
                for (int i = 0; i < UPDATED; ++i) {
                    paint(bars[i]->window, &PATCH);
                    VF_CHECK(bars[i]->d2d_immediate);
                }
                std::array<std::uint64_t, ROWS> generations = {};
                for (int i = 0; i < ROWS; ++i) {
                    generations[i] = bars[i]->d2d_generation;
                }

                const auto begin = Clock::now();
                SendMessageW(root, WM_EXITSIZEMOVE, 0, 0);
                if (sample >= 0) {
                    for (const auto* bar : bars) {
                        invalidated +=
                            GetUpdateRect(bar->window, nullptr, FALSE) != FALSE;
                    }
                }
                paint_pending(root);
                if (sample >= 0) {
                    times[sample] = std::chrono::duration<double, std::milli>(
                                        Clock::now() - begin)
                                        .count();
                    for (int i = 0; i < ROWS; ++i) {
                        rebuilt += bars[i]->d2d_generation != generations[i];
                    }
                }

                for (int i = 0; i < UPDATED; ++i) {
                    const auto before = bars[i]->d2d_generation;
                    paint(bars[i]->window, &PATCH);
                    VF_CHECK(!bars[i]->d2d_immediate &&
                             bars[i]->d2d_initialized);
                    if (sample >= 0) {
                        rebuilt_on_next_paint +=
                            bars[i]->d2d_generation != before;
                    }
                }
            }
            std::sort(times.begin(), times.end());
            std::puts(
                "rounds,children_invalidated,exit_rebuilds,"
                "next_paint_rebuilds,submit_p50_ms,submit_p95_ms");
            std::printf("%d,%d,%d,%d,%.3f,%.3f\n", SAMPLES, invalidated,
                        rebuilt, rebuilt_on_next_paint, times[SAMPLES / 2 - 1],
                        times[(95 * SAMPLES + 99) / 100 - 1]);
            return OK;
        }
    };

    void measure() {
        std::array<ProgressBar, ROWS> bars;
        MainWindows window;
        MeasureExit measure;
        VF_CHECK(window.construct() == OK && window.set_size(464, 362) == OK);
        for (int i = 0; i < ROWS; ++i) {
            auto& bar = bars[i];
            VF_CHECK(bar.set_position({6, 6 + 36 * i}) == OK &&
                     bar.set_size({380, 30}) == OK && bar.set_value(50) == OK &&
                     window.attach(bar) == OK);
            measure.bars[i] = Backend::get(bar);
        }
        VF_CHECK(window.show() == OK);
        VF_CHECK(Backend::run(measure.bars[0], measure) == OK);
        VF_CHECK(window.close() == OK && window.destruct() == OK);
    }
}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--measure") == 0) {
        measure();
    } else {
        VF_CHECK(argc == 1);
        verify();
    }
    return 0;
}
