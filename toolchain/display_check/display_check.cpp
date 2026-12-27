// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

// The common controls header needs the declarations from windows.h.
#include <commctrl.h>
#include <windowsx.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/slider.hpp>

#include "../../source/control/src/control_backend.hpp"
#include "report.hpp"

namespace display_check {
    namespace {
        using namespace view_ferry;
        using control_detail::Backend;
        using control_detail::ExtensionRequest;
        using namespace std::chrono_literals;
        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr unsigned INITIAL_PROGRESS = 0;
        constexpr unsigned PROGRESS_RANGE = 240;
        constexpr int INITIAL_SLIDER = 50;
        constexpr UINT_PTR SUBCLASS_ID = 1;

        template <typename Function>
        Function user32_function(const char* name) noexcept {
            const auto address =
                GetProcAddress(GetModuleHandleW(L"user32.dll"), name);
            Function function = nullptr;
            static_assert(sizeof(function) == sizeof(address), "pointer size");
            std::memcpy(&function, &address, sizeof(function));
            return function;
        }

        struct DpiFunctions {
            decltype(&SetProcessDpiAwarenessContext) set_process =
                user32_function<decltype(&SetProcessDpiAwarenessContext)>(
                    "SetProcessDpiAwarenessContext");
            decltype(&GetDpiForWindow) get_for_window =
                user32_function<decltype(&GetDpiForWindow)>("GetDpiForWindow");
            decltype(&GetWindowDpiAwarenessContext) get_context =
                user32_function<decltype(&GetWindowDpiAwarenessContext)>(
                    "GetWindowDpiAwarenessContext");
            decltype(&AreDpiAwarenessContextsEqual) equal_contexts =
                user32_function<decltype(&AreDpiAwarenessContextsEqual)>(
                    "AreDpiAwarenessContextsEqual");

            WindowSample sample(HWND window) const noexcept {
                WindowSample result;
                RECT client{};
                if (GetClientRect(window, &client)) {
                    result.width = client.right;
                    result.height = client.bottom;
                }
                if (get_for_window) {
                    result.dpi = get_for_window(window);
                }
                result.monitor =
                    MonitorFromWindow(window, MONITOR_DEFAULTTONULL);
                MONITORINFOEXW monitor{};
                monitor.cbSize = sizeof(monitor);
                if (result.monitor &&
                    GetMonitorInfoW(result.monitor, &monitor)) {
                    std::wmemcpy(result.device, monitor.szDevice,
                                 CCHDEVICENAME);
                }
                return result;
            }
        };

        class TracedSlider final : public Slider {
        public:
            int last_value() const noexcept { return last_value_; }

        private:
            void on_value_edited(int value) noexcept override {
                last_value_ = value;
            }
            int last_value_ = INITIAL_SLIDER;
        };

        class TracedProgress final : public ProgressBar {
        public:
            explicit TracedProgress(Trace& trace) noexcept : trace_(trace) {}

            bool hook() noexcept {
                auto& host = *Backend::get(*this);
                original_ = host.native_paint;
                if (!original_) {
                    return false;
                }
                if (!SetWindowSubclass(host.window, progress_proc, SUBCLASS_ID,
                                       reinterpret_cast<DWORD_PTR>(this))) {
                    return false;
                }
                host.native_paint = native_callback;
                return true;
            }

        private:
            struct PaintAttempt {
                Time start;
                std::uint64_t progress = 0;
                unsigned segment = 0;
                Phase phase = Phase::IDLE;
                bool reached_callback = false;
                bool failed = false;
            };

            static ErrorCode native_callback(Control& control,
                                             ID2D1HwndRenderTarget& target,
                                             const RECT& client) noexcept {
                auto& progress = static_cast<TracedProgress&>(control);
                auto* attempt = progress.attempt_;
                if (attempt) {
                    attempt->start = Clock::now();
                    attempt->segment = progress.trace_.segment;
                    attempt->progress = progress.trace_.updates;
                    attempt->phase = progress.phase_;
                    attempt->reached_callback = true;
                }
                return progress.original_(control, target, client);
            }

            void on_draw_error(ErrorCode) noexcept override {
                ++trace_.draw_errors;
                if (attempt_) {
                    attempt_->failed = true;
                }
            }

            static LRESULT CALLBACK progress_proc(HWND window, UINT msg,
                                                  WPARAM w, LPARAM l,
                                                  UINT_PTR id,
                                                  DWORD_PTR data) noexcept {
                auto& self = *reinterpret_cast<TracedProgress*>(data);
                if (msg == WM_NCDESTROY) {
                    Backend::get(self)->native_paint = self.original_;
                    RemoveWindowSubclass(window, progress_proc, id);
                }
                if (msg != WM_PAINT || self.attempt_) {
                    return DefSubclassProc(window, msg, w, l);
                }
                PaintAttempt attempt;
                self.attempt_ = &attempt;
                const auto result = DefSubclassProc(window, msg, w, l);
                const auto finished = Clock::now();
                self.attempt_ = nullptr;
                if (attempt.reached_callback && !attempt.failed) {
                    self.record(attempt, finished);
                }
                return result;
            }

            void record(const PaintAttempt& attempt, Time finished) noexcept {
                if (attempt.progress != trace_.last_painted_update) {
                    trace_.last_painted_update = attempt.progress;
                    ++trace_.painted_updates;
                }
                if (trace_.paint_count < trace_.paints.size()) {
                    trace_.paints[trace_.paint_count++] = {
                        attempt.start, finished, attempt.progress,
                        attempt.segment, attempt.phase};
                } else {
                    ++trace_.discarded_paints;
                }
            }

        public:
            void set_phase(Phase phase) noexcept { phase_ = phase; }

        private:
            Trace& trace_;
            Backend::NativePaint original_ = nullptr;
            PaintAttempt* attempt_ = nullptr;
            Phase phase_ = Phase::IDLE;
        };

        class DisplayCheck {
        public:
            DisplayCheck(Trace& trace, const DpiFunctions& dpi) noexcept
                : trace_(trace), dpi_(dpi), progress_(trace) {}

            bool open() {
                if (window_.construct() != OK ||
                    window_.set_title("ViewFerry Windows display check") !=
                        OK ||
                    window_.set_size(650, 270) != OK ||
                    heading_.set_style(LabelStyle::TITLE) != OK ||
                    heading_.set_text("Windows display check") != OK ||
                    drag_help_.set_text("Drag out above the slider, move "
                                        "sideways, then release.") != OK ||
                    resize_help_.set_text("Resize an edge for three seconds "
                                          "while this bar advances.") != OK ||
                    dpi_help_.set_text("Move this window to a display with "
                                       "different scaling.") != OK ||
                    report_help_.set_style(LabelStyle::MUTED) != OK ||
                    report_help_.set_text(
                        "Close the window to save the report.") != OK ||
                    slider_.set_value(INITIAL_SLIDER) != OK ||
                    progress_.set_range(0, PROGRESS_RANGE) != OK ||
                    !place(heading_, 14, 35) || !place(drag_help_, 58, 24) ||
                    !place(slider_, 82, 34) || !place(resize_help_, 130, 24) ||
                    !place(progress_, 159, 28) || !place(dpi_help_, 196, 24) ||
                    !place(report_help_, 224, 24) || window_.relayout() != OK) {
                    return false;
                }

                struct Install final : ExtensionRequest {
                    explicit Install(DisplayCheck& app) noexcept : app_(app) {}
                    ErrorCode apply() noexcept override {
                        return app_.install()
                                   ? OK
                                   : ErrorCode::WINDOW_OPERATION_FAILED;
                    }
                    DisplayCheck& app_;
                } install(*this);
                return Backend::run(Backend::get(progress_), install) == OK &&
                       window_.show() == OK;
            }

            MainWindows& window() noexcept { return window_; }

            void animate(const std::atomic<bool>& stop) noexcept {
                struct Update final : ExtensionRequest {
                    Update(TracedProgress& progress, Trace& trace) noexcept
                        : progress_(progress), trace_(trace) {}
                    ErrorCode apply() noexcept override {
                        // A request can reach the detached backend as the
                        // window closes. Its route lock is then held.
                        if (!Backend::get(progress_)->owner) {
                            return ErrorCode::WINDOW_CLOSING;
                        }
                        const auto next = (value_ + 1) % (PROGRESS_RANGE + 1);
                        const auto result = progress_.set_value(next);
                        if (result == OK) {
                            value_ = next;
                            ++trace_.updates;
                        }
                        return result;
                    }
                    TracedProgress& progress_;
                    Trace& trace_;
                    unsigned value_ = INITIAL_PROGRESS;
                } update(progress_, trace_);
                auto deadline = Clock::now();
                while (!stop.load(std::memory_order_relaxed)) {
                    if (Backend::run(Backend::get(progress_), update) != OK) {
                        return;
                    }
                    deadline += 16ms;
                    const auto now = Clock::now();
                    if (deadline < now) {
                        deadline = now + 16ms;
                    }
                    std::this_thread::sleep_until(deadline);
                }
            }

            bool exercise() {
                const auto send = [](HWND window, UINT msg, WPARAM w = 0,
                                     LPARAM l = 0) {
                    DWORD_PTR result = 0;
                    return SendMessageTimeoutW(window, msg, w, l,
                                               SMTO_ABORTIFHUNG | SMTO_BLOCK,
                                               2000, &result) != 0;
                };
                RECT size{};
                if (!GetClientRect(slider_hwnd_, &size)) {
                    return false;
                }
                const int x = size.right / 3;
                const int y = size.bottom / 2;
                if (!send(slider_hwnd_, WM_LBUTTONDOWN, MK_LBUTTON,
                          MAKELPARAM(x, y)) ||
                    !send(slider_hwnd_, WM_MOUSEMOVE, MK_LBUTTON,
                          MAKELPARAM(x * 2, -14)) ||
                    !send(slider_hwnd_, WM_MOUSEMOVE, MK_LBUTTON,
                          MAKELPARAM(x, -22)) ||
                    !send(slider_hwnd_, WM_LBUTTONUP, 0, MAKELPARAM(x, -22))) {
                    return false;
                }

                RECT proposed{};
                if (!GetWindowRect(root_, &proposed) ||
                    !send(root_, WM_ENTERSIZEMOVE)) {
                    return false;
                }
                proposed.right += 64;
                if (!send(root_, WM_SIZING, WMSZ_RIGHT,
                          reinterpret_cast<LPARAM>(&proposed)) ||
                    window_.set_size(714, 300) != OK) {
                    return false;
                }
                std::this_thread::sleep_for(300ms);
                if (!send(root_, WM_EXITSIZEMOVE)) {
                    return false;
                }
                exercise_monitor_move();
                return true;
            }

        private:
            void exercise_monitor_move() noexcept {
                struct Candidate {
                    HMONITOR original;
                    RECT work{};
                    bool found = false;
                } candidate{MonitorFromWindow(root_, MONITOR_DEFAULTTONULL)};
                if (!candidate.original) {
                    return;
                }
                EnumDisplayMonitors(
                    nullptr, nullptr,
                    [](HMONITOR monitor, HDC, LPRECT,
                       LPARAM data) noexcept -> BOOL {
                        auto& result = *reinterpret_cast<Candidate*>(data);
                        if (monitor == result.original) {
                            return TRUE;
                        }
                        MONITORINFO info{};
                        info.cbSize = sizeof(info);
                        if (!GetMonitorInfoW(monitor, &info)) {
                            return TRUE;
                        }
                        result.work = info.rcWork;
                        result.found = true;
                        return FALSE;
                    },
                    reinterpret_cast<LPARAM>(&candidate));
                RECT original{};
                if (!candidate.found || !GetWindowRect(root_, &original)) {
                    return;
                }
                const LONG width = original.right - original.left;
                const LONG height = original.bottom - original.top;
                const LONG x = candidate.work.left +
                               (std::max)(0L, (candidate.work.right -
                                               candidate.work.left - width) /
                                                  2);
                const LONG y = candidate.work.top +
                               (std::max)(0L, (candidate.work.bottom -
                                               candidate.work.top - height) /
                                                  2);
                trace_.smoke_monitor_attempted = true;
                trace_.smoke_monitor_before = dpi_.sample(root_);
                if (window_.set_position(x, y) == OK) {
                    std::this_thread::sleep_for(140ms);
                    trace_.smoke_monitor_after = dpi_.sample(root_);
                    (void)window_.set_position(original.left, original.top);
                }
            }

            bool place(Control& control, int top, int height) noexcept {
                const LayoutConstraints anchors{
                    layout_pixels(20),
                    layout_pixels(static_cast<float>(top)),
                    layout_pixels(20),
                    {},
                    {},
                    layout_pixels(static_cast<float>(height))};
                return window_.attach(control) == OK &&
                       window_.set_layout(control, anchors) == OK;
            }

            bool install() noexcept {
                slider_hwnd_ = Backend::get(slider_)->window;
                root_ = GetAncestor(slider_hwnd_, GA_ROOT);
                if (!root_ || !slider_hwnd_ ||
                    !SetWindowSubclass(slider_hwnd_, slider_proc, SUBCLASS_ID,
                                       reinterpret_cast<DWORD_PTR>(this)) ||
                    !SetWindowSubclass(root_, root_proc, SUBCLASS_ID,
                                       reinterpret_cast<DWORD_PTR>(this)) ||
                    !progress_.hook()) {
                    return false;
                }
                trace_.first = trace_.last = dpi_.sample(root_);
                dpi_baseline_ = trace_.first;
                trace_.per_monitor_v2 =
                    dpi_.get_context && dpi_.equal_contexts &&
                    dpi_.equal_contexts(
                        dpi_.get_context(root_),
                        DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
                EnumDisplayMonitors(
                    nullptr, nullptr,
                    [](HMONITOR, HDC, LPRECT, LPARAM output) noexcept -> BOOL {
                        ++*reinterpret_cast<unsigned*>(output);
                        return TRUE;
                    },
                    reinterpret_cast<LPARAM>(&trace_.monitor_count));
                return true;
            }

            void capture_drag() noexcept {
                drag_.final_value = slider_.last_value();
                if (trace_.drag_count < trace_.drags.size()) {
                    trace_.drags[trace_.drag_count++] = drag_;
                } else {
                    ++trace_.discarded_events;
                }
                dragging_ = false;
            }

            static bool inside(HWND window, LPARAM location) noexcept {
                RECT bounds{};
                return GetClientRect(window, &bounds) &&
                       PtInRect(&bounds, {GET_X_LPARAM(location),
                                          GET_Y_LPARAM(location)});
            }

            static LRESULT CALLBACK slider_proc(HWND window, UINT msg, WPARAM w,
                                                LPARAM l, UINT_PTR id,
                                                DWORD_PTR data) noexcept {
                auto& self = *reinterpret_cast<DisplayCheck*>(data);
                switch (msg) {
                    case WM_LBUTTONDOWN: {
                        if (self.dragging_ || !inside(window, l)) {
                            break;
                        }
                        self.drag_ = {};
                        self.drag_.first_value = self.slider_.last_value();
                        self.dragging_ = true;
                        const auto result = DefSubclassProc(window, msg, w, l);
                        self.drag_.captured = GetCapture() == window;
                        if (self.dragging_ && !self.drag_.captured) {
                            self.capture_drag();
                        }
                        return result;
                    }
                    case WM_MOUSEMOVE: {
                        if (!self.dragging_ || GetCapture() != window ||
                            inside(window, l)) {
                            break;
                        }
                        const auto before = self.slider_.last_value();
                        ++self.drag_.outside_moves;
                        const auto result = DefSubclassProc(window, msg, w, l);
                        if (self.dragging_ &&
                            self.slider_.last_value() != before) {
                            ++self.drag_.outside_edits;
                        }
                        return result;
                    }
                    case WM_LBUTTONUP: {
                        if (!self.dragging_) {
                            break;
                        }
                        self.drag_.outside_release = !inside(window, l);
                        self.drag_.captured_at_release = GetCapture() == window;
                        self.releasing_ = true;
                        const auto result = DefSubclassProc(window, msg, w, l);
                        self.releasing_ = false;
                        self.drag_.released = GetCapture() != window;
                        self.capture_drag();
                        return result;
                    }
                    case WM_NCDESTROY:
                        RemoveWindowSubclass(window, slider_proc, id);
                        [[fallthrough]];
                    case WM_CANCELMODE:
                    case WM_CAPTURECHANGED:
                        if (self.dragging_ && !self.releasing_) {
                            self.drag_.cancelled = true;
                            self.capture_drag();
                        }
                        break;
                }
                return DefSubclassProc(window, msg, w, l);
            }

            void motion_phase(Phase phase) noexcept {
                if (phase != phase_) {
                    ++trace_.segment;
                }
                phase_ = phase;
                progress_.set_phase(phase);
            }

            void finish_motion(HWND window) noexcept {
                if (!in_motion_) {
                    return;
                }
                motion_.finish = Clock::now();
                motion_.after = dpi_.sample(window);
                motion_.phase = phase_;
                motion_.updates = trace_.updates - motion_.updates;
                motion_.painted_updates =
                    trace_.painted_updates - motion_.painted_updates;
                if (trace_.motion_count < trace_.motions.size()) {
                    trace_.motions[trace_.motion_count++] = motion_;
                } else {
                    ++trace_.discarded_events;
                }
                in_motion_ = false;
                motion_phase(Phase::IDLE);
            }

            static LRESULT CALLBACK root_proc(HWND window, UINT msg, WPARAM w,
                                              LPARAM l, UINT_PTR id,
                                              DWORD_PTR data) noexcept {
                auto& self = *reinterpret_cast<DisplayCheck*>(data);
                auto& trace = self.trace_;
                switch (msg) {
                    case WM_ENTERSIZEMOVE:
                        self.in_motion_ = true;
                        self.motion_ = {};
                        self.motion_.start = Clock::now();
                        self.motion_.before = self.dpi_.sample(window);
                        self.motion_.updates = trace.updates;
                        self.motion_.painted_updates = trace.painted_updates;
                        self.motion_phase(Phase::UNCLASSIFIED);
                        break;
                    case WM_MOVING:
                    case WM_SIZING:
                        if (self.in_motion_) {
                            self.motion_phase(msg == WM_MOVING ? Phase::MOVE
                                                               : Phase::RESIZE);
                        }
                        break;
                    case WM_NCDESTROY:
                        trace.last = self.dpi_.sample(window);
                        RemoveWindowSubclass(window, root_proc, id);
                        [[fallthrough]];
                    case WM_EXITSIZEMOVE:
                        self.finish_motion(window);
                        break;
                    case WM_DPICHANGED: {
                        DpiChange change;
                        change.before = self.dpi_baseline_;
                        change.event_x = LOWORD(w);
                        change.event_y = HIWORD(w);
                        if (l) {
                            change.suggested =
                                *reinterpret_cast<const RECT*>(l);
                        }
                        const auto result = DefSubclassProc(window, msg, w, l);
                        change.after = trace.last = self.dpi_.sample(window);
                        self.dpi_baseline_ = change.after;
                        if (trace.dpi_count < trace.dpi_changes.size()) {
                            trace.dpi_changes[trace.dpi_count++] = change;
                        } else {
                            ++trace.discarded_events;
                        }
                        return result;
                    }
                    case WM_WINDOWPOSCHANGED: {
                        const auto result = DefSubclassProc(window, msg, w, l);
                        trace.last = self.dpi_.sample(window);
                        if (trace.last.dpi == self.dpi_baseline_.dpi) {
                            self.dpi_baseline_ = trace.last;
                        }
                        return result;
                    }
                }
                return DefSubclassProc(window, msg, w, l);
            }

            Trace& trace_;
            const DpiFunctions& dpi_;
            Drag drag_;
            Motion motion_;
            WindowSample dpi_baseline_;
            Phase phase_ = Phase::IDLE;
            bool in_motion_ = false;
            bool dragging_ = false;
            bool releasing_ = false;
            HWND root_ = nullptr;
            HWND slider_hwnd_ = nullptr;
            Label heading_, drag_help_, resize_help_, dpi_help_, report_help_;
            TracedSlider slider_;
            TracedProgress progress_;
            MainWindows window_;
        };

        class Animation {
        public:
            explicit Animation(DisplayCheck& app)
                : thread_([this, &app] { app.animate(stop_); }) {}
            ~Animation() { finish(); }
            void finish() {
                stop_.store(true, std::memory_order_relaxed);
                if (thread_.joinable()) {
                    thread_.join();
                }
            }

        private:
            std::atomic<bool> stop_{false};
            std::thread thread_;
        };

        bool private_desktop() noexcept {
            const auto input = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
            if (!input) {
                return false;
            }
            wchar_t input_name[256]{};
            wchar_t current_name[256]{};
            const bool readable =
                GetUserObjectInformationW(input, UOI_NAME, input_name,
                                          sizeof(input_name), nullptr) &&
                GetUserObjectInformationW(
                    GetThreadDesktop(GetCurrentThreadId()), UOI_NAME,
                    current_name, sizeof(current_name), nullptr);
            CloseDesktop(input);
            return readable &&
                   std::wcsncmp(current_name, L"ViewFerryTests_", 15) == 0 &&
                   std::wcscmp(current_name, input_name) != 0;
        }

        std::filesystem::path default_report() {
            SYSTEMTIME time{};
            GetLocalTime(&time);
            char name[96]{};
            std::snprintf(
                name, sizeof(name),
                "viewferry-display-check-%04u%02u%02u-%02u%02u%02u-%lu.txt",
                static_cast<unsigned>(time.wYear),
                static_cast<unsigned>(time.wMonth),
                static_cast<unsigned>(time.wDay),
                static_cast<unsigned>(time.wHour),
                static_cast<unsigned>(time.wMinute),
                static_cast<unsigned>(time.wSecond), GetCurrentProcessId());
            return std::filesystem::temp_directory_path() / name;
        }

        int run(bool smoke, const std::filesystem::path& report_path) {
            const DpiFunctions dpi;
            if (dpi.set_process) {
                (void)dpi.set_process(
                    DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
            }
            if (smoke && !private_desktop()) {
                std::fputs(
                    "Run --smoke through the ViewFerry private desktop "
                    "launcher.\n",
                    stderr);
                return 2;
            }
            std::fwprintf(stderr, L"Report will be saved to %ls\n",
                          report_path.c_str());

            auto trace = std::make_unique<Trace>();
            trace->smoke = smoke;
            DisplayCheck app(*trace, dpi);
            if (!app.open()) {
                std::fputs("Could not open the ViewFerry display check.\n",
                           stderr);
                return 1;
            }
            Animation animation(app);
            const bool actions = !smoke || app.exercise();
            if (smoke) {
                animation.finish();
                if (app.window().close() != OK) {
                    return 1;
                }
            }
            const auto waited = app.window().wait_closed();
            animation.finish();
            const auto destructed = app.window().destruct();
            auto report = make_report(*trace);
            std::fputs(report.c_str(), stdout);
            std::ofstream file(report_path, std::ios::binary | std::ios::trunc);
            file << report;
            file.close();
            if (!file) {
                std::fputs("Could not write the display check report.\n",
                           stderr);
                return 1;
            }
            return actions && waited == OK && destructed == OK &&
                           (!smoke || check_smoke(*trace))
                       ? 0
                       : 1;
        }
    }  // namespace
}  // namespace display_check

int wmain(int argc, wchar_t** argv) {
    using namespace display_check;
    try {
        bool smoke = false;
        std::filesystem::path report;
        for (int i = 1; i < argc; ++i) {
            if (std::wcscmp(argv[i], L"--smoke") == 0) {
                smoke = true;
            } else if (std::wcscmp(argv[i], L"--report") == 0 && i + 1 < argc) {
                report = argv[++i];
            } else {
                std::fputs(
                    "Usage: view_ferry_display_check [--report FILE] "
                    "[--smoke]\n",
                    stderr);
                return 2;
            }
        }
        if (report.empty()) {
            report = default_report();
        }
        return run(smoke, report);
    } catch (...) {
        std::fputs("The display check failed.\n", stderr);
        return 1;
    }
}
