// SPDX-License-Identifier: Apache-2.0

#include "report.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <vector>

namespace display_check {
    namespace {
        const char* phase_name(Phase phase) noexcept {
            switch (phase) {
                case Phase::IDLE:
                    return "steady";
                case Phase::MOVE:
                    return "window move";
                case Phase::RESIZE:
                    return "edge resize";
                case Phase::UNCLASSIFIED:
                    return "unclassified move/resize";
            }
            return "unknown";
        }

        double ms(Time from, Time to) noexcept {
            return std::chrono::duration<double, std::milli>(to - from).count();
        }

        template <typename T>
        void window(T& out, const WindowSample& sample) {
            out << sample.width << 'x' << sample.height << " client, DPI ";
            if (sample.dpi) {
                out << sample.dpi;
            } else {
                out << "unknown";
            }
            if (sample.device[0]) {
                out << " on ";
                // Win32 display names have the form \\.\DISPLAYn.
                for (const wchar_t* p = sample.device; *p; ++p) {
                    out << (*p >= 32 && *p <= 126 ? static_cast<char>(*p)
                                                  : '?');
                }
            }
        }

        void quantiles(std::ostringstream& out, const char* label,
                       std::vector<double>& values) {
            out << "  " << label << ": n=" << values.size();
            if (values.empty()) {
                out << " (no interval)\n";
                return;
            }
            std::sort(values.begin(), values.end());
            const auto percentile = [&](std::size_t percent) {
                const auto rank = (values.size() * percent + 99) / 100;
                return values[rank - 1];
            };
            out << ", p50=" << percentile(50) << " ms, p95=" << percentile(95)
                << " ms, max=" << values.back() << " ms\n";
        }

        void timing(std::ostringstream& out, const Trace& trace, Phase phase) {
            std::vector<double> draw_intervals;
            std::vector<double> completion_intervals;
            std::vector<double> advanced_intervals;
            std::vector<double> paint_times;
            const PaintSample* previous = nullptr;
            const PaintSample* previous_advanced = nullptr;
            for (std::size_t i = 0; i < trace.paint_count; ++i) {
                const auto& sample = trace.paints[i];
                if (sample.phase != phase) {
                    continue;
                }
                paint_times.push_back(ms(sample.start, sample.finish));
                if (!previous || previous->segment != sample.segment) {
                    previous_advanced = &sample;
                } else {
                    draw_intervals.push_back(ms(previous->start, sample.start));
                    completion_intervals.push_back(
                        ms(previous->finish, sample.finish));
                    if (sample.progress != previous_advanced->progress) {
                        advanced_intervals.push_back(
                            ms(previous_advanced->finish, sample.finish));
                        previous_advanced = &sample;
                    }
                }
                previous = &sample;
            }
            out << '\n' << phase_name(phase) << '\n';
            quantiles(out,
                      trace.native_draw_callbacks
                          ? "native draw callback start interval"
                          : "invalidated WM_PAINT start interval",
                      draw_intervals);
            quantiles(out, "application paint completion interval",
                      completion_intervals);
            quantiles(out, "new progress value paint completion interval",
                      advanced_intervals);
            quantiles(out,
                      trace.native_draw_callbacks
                          ? "draw callback start to WM_PAINT return"
                          : "invalidated WM_PAINT handler time",
                      paint_times);
        }
    }  // namespace

    std::string make_report(const Trace& trace) {
        std::ostringstream out;
        out << std::fixed << std::setprecision(3);
        out << "ViewFerry Windows display check\n"
            << "Mode: "
            << (trace.smoke ? "synthetic private-desktop smoke"
                            : "manual display check")
            << "\nPaint measurement: "
            << (trace.native_draw_callbacks
                    ? "native Direct2D progress callback"
                    : "public SDK, invalidated Win32 WM_PAINT")
            << "\nDisplays enumerated: " << trace.monitor_count
            << "\nWindow uses Per-Monitor V2: "
            << (trace.per_monitor_v2 ? "yes" : "no or unavailable") << '\n';
        out << "Initial: ";
        window(out, trace.first);
        out << "\nLatest: ";
        window(out, trace.last);
        out << "\n\nPointer capture\n";
        unsigned captured = 0;
        for (std::size_t i = 0; i < trace.drag_count; ++i) {
            const auto& drag = trace.drags[i];
            captured += drag.passed();
            out << "  Drag " << i + 1 << ": acquired=" << drag.captured
                << ", captured outside moves=" << drag.outside_moves
                << ", outside value edits=" << drag.outside_edits
                << ", outside release=" << drag.outside_release
                << ", captured before release=" << drag.captured_at_release
                << ", capture gone=" << drag.released
                << ", cancelled=" << drag.cancelled << ", value "
                << drag.first_value << " -> " << drag.final_value << '\n';
        }
        if (trace.smoke) {
            out << "  Physical input: NOT COVERED (directed messages)\n";
        } else if (captured) {
            out << "  Observed a captured drag with value changes and release "
                   "outside the slider.\n";
        } else {
            out << "  NOT COVERED: no completed drag with the required outside "
                   "movement and release.\n";
        }

        out << "\nWindow move/resize\n";
        bool resize_covered = false;
        bool resize_stalled = false;
        for (std::size_t i = 0; i < trace.motion_count; ++i) {
            const auto& motion = trace.motions[i];
            const auto duration = ms(motion.start, motion.finish);
            out << "  " << phase_name(motion.phase) << " (" << duration
                << " ms): ";
            window(out, motion.before);
            out << " -> ";
            window(out, motion.after);
            out << ", accepted progress updates=" << motion.updates
                << ", distinct progress values painted="
                << motion.painted_updates << '\n';
            if (motion.phase == Phase::RESIZE && duration >= 1000 &&
                (motion.before.width != motion.after.width ||
                 motion.before.height != motion.after.height)) {
                resize_covered = true;
                resize_stalled |=
                    motion.updates < 2 || motion.painted_updates < 2;
            }
        }
        if (trace.smoke || !resize_covered) {
            out << "  Sustained physical resize: NOT COVERED\n";
        } else {
            out << "  Sustained physical resize: "
                << (resize_stalled
                        ? "progress failed to advance during a gesture"
                        : "progress advanced during recorded gestures")
                << '\n';
        }

        out << "\nDPI transitions\n";
        if (trace.smoke_monitor_attempted) {
            out << "  Private desktop monitor move: ";
            window(out, trace.smoke_monitor_before);
            out << " -> ";
            window(out, trace.smoke_monitor_after);
            out << '\n';
        }
        bool changed = false;
        for (std::size_t i = 0; i < trace.dpi_count; ++i) {
            const auto& dpi = trace.dpi_changes[i];
            changed |= dpi.before.monitor != dpi.after.monitor &&
                       dpi.before.dpi && dpi.after.dpi &&
                       dpi.before.dpi != dpi.after.dpi &&
                       dpi.after.dpi == dpi.event_x;
            out << "  WM_DPICHANGED " << dpi.event_x << 'x' << dpi.event_y
                << ", suggested outer size "
                << (dpi.suggested.right - dpi.suggested.left) << 'x'
                << (dpi.suggested.bottom - dpi.suggested.top) << ": ";
            window(out, dpi.before);
            out << " -> ";
            window(out, dpi.after);
            out << '\n';
        }
        if (!changed) {
            out << "  Cross-monitor DPI: NOT COVERED (requires a move between "
                   "displays with different scaling)\n";
        } else {
            out << "  Cross-monitor DPI: observed transition between distinct "
                   "display handles and DPI values.\n";
        }
        if (trace.smoke) {
            out << "  Physical cross-monitor appearance: NOT COVERED\n";
        }

        out << "\nAnimation: accepted updates="
            << trace.updates.load(std::memory_order_relaxed)
            << ", distinct values painted=" << trace.painted_updates
            << ", draw errors=" << trace.draw_errors
            << ", paints discarded=" << trace.discarded_paints
            << ", events discarded=" << trace.discarded_events << '\n'
            << "Application paint completion is the return from WM_PAINT "
               "handling. ";
        if (trace.native_draw_callbacks) {
            out << "The native Direct2D draw started inside that message. ";
        } else {
            out << "The public SDK build samples the value before that message "
                   "and does not observe the native draw callback directly. ";
        }
        out << "Windows compositor presentation and display scanout are NOT "
               "MEASURED.\n"
            << "Intervals do not span gesture boundaries. Sample buffer keeps "
               "the first "
            << MAX_PAINTS << " paint completions.\n";
        timing(out, trace, Phase::IDLE);
        timing(out, trace, Phase::MOVE);
        timing(out, trace, Phase::RESIZE);
        timing(out, trace, Phase::UNCLASSIFIED);
        return out.str();
    }

    bool check_smoke(const Trace& trace) noexcept {
        if (!trace.smoke || trace.drag_count == 0 || !trace.drags[0].passed() ||
            trace.paint_count < 4 || trace.draw_errors != 0) {
            return false;
        }
        for (std::size_t i = 0; i < trace.motion_count; ++i) {
            const auto& motion = trace.motions[i];
            if (motion.phase == Phase::RESIZE && motion.updates >= 2 &&
                motion.painted_updates >= 2 &&
                motion.before.width != motion.after.width) {
                return true;
            }
        }
        return false;
    }
}  // namespace display_check
