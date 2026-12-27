// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

// The MinGW Common Controls header uses definitions from windows.h.
#include <commctrl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/panel.hpp>

#include "control_backend.hpp"

#define CHECK(expression)                                                 \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    using Clock = std::chrono::steady_clock;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr int PANELS = 8;
    constexpr int WARMUPS = 5;
    constexpr int SAMPLES = 48;
    constexpr RECT PATCH = {1, 1, 31, 13};

    LRESULT CALLBACK count_paints(HWND hwnd, UINT message, WPARAM w, LPARAM l,
                                  UINT_PTR, DWORD_PTR data) noexcept {
        if (message == WM_PAINT) {
            ++*reinterpret_cast<int*>(data);
        }
        return DefSubclassProc(hwnd, message, w, l);
    }

    template <typename Node>
    auto count_factories(const std::array<Node*, PANELS>& panels, int) noexcept
        -> decltype(!!panels[0]->owner->d2d_factory, 0) {
        return panels[0]->owner->d2d_factory ? 1 : 0;
    }

    // Older VF_SOURCE checkouts keep one factory on each painted panel.
    template <typename Node>
    int count_factories(const std::array<Node*, PANELS>& panels,
                        long) noexcept {
        int result = 0;
        for (const auto* panel : panels) {
            result += !!panel->d2d_factory;
        }
        return result;
    }

    struct Trial : control_detail::ExtensionRequest {
        Trial(bool immediate, const RECT* region) noexcept
            : immediate(immediate), region(region) {}

        ErrorCode apply() noexcept override {
            panels[0]->owner->interactive_move = immediate;
            for (auto* panel : panels) {
                CHECK(panel->owner == panels[0]->owner &&
                      panel->background_only && !panel->native_paint);
                CHECK(SetWindowSubclass(panel->window, count_paints, 1,
                                        reinterpret_cast<DWORD_PTR>(&draws)));
            }

            std::array<double, SAMPLES> times = {};
            for (int pass = -WARMUPS; pass < SAMPLES; ++pass) {
                if (pass == 0) {
                    draws = 0;
                }
                const auto start = Clock::now();
                for (auto* panel : panels) {
                    CHECK(RedrawWindow(
                        panel->window, region, nullptr,
                        RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE));
                }
                if (pass >= 0) {
                    times[pass] = std::chrono::duration<double, std::milli>(
                                      Clock::now() - start)
                                      .count();
                }
            }

            int targets = 0;
            for (auto* panel : panels) {
                targets += !!panel->d2d_target;
                CHECK(RemoveWindowSubclass(panel->window, count_paints, 1));
            }
            const auto factories = count_factories(panels, 0);
            CHECK(draws == PANELS * SAMPLES);
            std::sort(times.begin(), times.end());
            std::printf("%s,%s,%d,%d,%d,%.3f,%.3f\n",
                        immediate ? "immediate" : "normal",
                        region ? "partial" : "full", draws, targets, factories,
                        times[SAMPLES / 2 - 1],
                        times[(95 * SAMPLES + 99) / 100 - 1]);
            return OK;
        }

        bool immediate;
        const RECT* region;
        std::array<Backend*, PANELS> panels = {};
        int draws = 0;
    };

    void measure(bool immediate, const RECT* region) {
        std::array<Panel, PANELS> panels;
        MainWindows window;
        Trial trial(immediate, region);
        CHECK(window.construct() == OK && window.set_size(464, 360) == OK);
        for (int i = 0; i < PANELS; ++i) {
            auto& panel = panels[i];
            CHECK(panel.set_position({6, 6 + 36 * i}) == OK &&
                  panel.set_size({380, 32}) == OK &&
                  window.attach(panel) == OK);
            trial.panels[i] = Backend::get(panel);
        }
        CHECK(window.show() == OK);
        CHECK(Backend::run(trial.panels[0], trial) == OK);
        CHECK(window.close() == OK && window.destruct() == OK);
    }
}  // namespace

int main() {
    std::puts(
        "mode,damage,paints,targets,factories,submit_p50_ms,submit_p95_ms");
    for (bool immediate : {false, true}) {
        measure(immediate, &PATCH);
        measure(immediate, nullptr);
    }
}
