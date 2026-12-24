// SPDX-License-Identifier: Apache-2.0

#include <dwmapi.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>

#include "../source/control/src/control_backend.hpp"

namespace {
    // Instrument this executable only. Count ordinary C++ allocations on
    // the measured thread, excluding COM, driver and over-aligned storage.
    thread_local unsigned long long allocations = 0;
    thread_local unsigned long long allocated_bytes = 0;
}  // namespace

void* operator new(std::size_t bytes) {
    if (void* memory = std::malloc(bytes ? bytes : 1)) {
        ++allocations;
        allocated_bytes += bytes;
        return memory;
    }
    throw std::bad_alloc();
}

void* operator new[](std::size_t bytes) { return ::operator new(bytes); }

void* operator new(std::size_t bytes, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(bytes);
    } catch (...) {
        return nullptr;
    }
}

void* operator new[](std::size_t bytes, const std::nothrow_t&) noexcept {
    return ::operator new(bytes, std::nothrow);
}

void operator delete(void* address, const std::nothrow_t&) noexcept {
    std::free(address);
}
void operator delete[](void* address, const std::nothrow_t&) noexcept {
    std::free(address);
}
void operator delete(void* address) noexcept { std::free(address); }
void operator delete[](void* address) noexcept { std::free(address); }
void operator delete(void* address, std::size_t) noexcept {
    std::free(address);
}
void operator delete[](void* address, std::size_t) noexcept {
    std::free(address);
}

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    using Clock = std::chrono::steady_clock;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr int WIDTH = 360;
    constexpr int HEIGHT = 24;
    constexpr int ROWS = 4;
    constexpr int FRAMES = 60;

    // Replay the real native painter four times against one larger target.
    // This measures batching only. There is no shared input or HWND tree.
    struct Bars final : ProgressBar {
        Backend::NativePaint original = nullptr;

        static ErrorCode tiled(Control& self, ID2D1HwndRenderTarget& target,
                               const RECT&) noexcept {
            auto& bar = static_cast<Bars&>(self);
            const RECT row = {0, 0, WIDTH, HEIGHT};
            ErrorCode result = OK;
            for (int i = 0; i < ROWS && result == OK; ++i) {
                target.SetTransform(D2D1::Matrix3x2F::Translation(
                    0.0f, static_cast<float>(i * HEIGHT)));
                result = bar.original(self, target, row);
            }
            target.SetTransform(D2D1::Matrix3x2F::Identity());
            return result;
        }
    };

    struct Canvas final : Control {
        void on_draw(const ControlDrawEvent& event) noexcept override {
            for (int i = 0; i < event.size.height / HEIGHT; ++i) {
                const int y = i * HEIGHT;
                event.context.fill_rounded_rect(
                    {0, y, WIDTH, HEIGHT}, HEIGHT / 2, {231, 235, 240, 255});
                event.context.fill_rounded_rect(
                    {3, y + 3, (WIDTH - 6) / 2, HEIGHT - 6}, (HEIGHT - 6) / 2,
                    {59, 130, 246, 255});
            }
        }
    };

    bool cpu_time(unsigned long long& result) noexcept {
        FILETIME created, exited, kernel, user;
        if (!GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel,
                            &user)) {
            return false;
        }
        result =
            ((static_cast<unsigned long long>(kernel.dwHighDateTime) << 32) |
             kernel.dwLowDateTime) +
            ((static_cast<unsigned long long>(user.dwHighDateTime) << 32) |
             user.dwLowDateTime);
        return true;
    }

    struct Frame final : control_detail::ExtensionRequest {
        int count = 0;
        bool immediate = false;
        bool cpu = false;
        int frame = 0;
        Backend* hosts[ROWS] = {};
        unsigned long long start_cpu = 0, end_cpu = 0;
        int rebuilds = 0;
        unsigned long long calls = 0, bytes = 0;
        Clock::time_point started;
        double wall_ms = 0;
        std::array<double, FRAMES> submit = {};
        std::array<double, FRAMES> flushed = {};

        ErrorCode apply() noexcept override {
            if (frame == -5) {
                hosts[0]->owner->interactive_move = immediate;
                if (!cpu && count == 1) {
                    auto& bar = static_cast<Bars&>(hosts[0]->control);
                    bar.original = hosts[0]->native_paint;
                    if (!bar.original) {
                        return ErrorCode::INVALID_STATE;
                    }
                    hosts[0]->native_paint = Bars::tiled;
                }
            }
            if (frame == 0 && !cpu_time(start_cpu)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            const RECT client = {0, 0, WIDTH, HEIGHT * ROWS / count};
            const auto before_calls = allocations;
            const auto before_bytes = allocated_bytes;
            const auto start = Clock::now();
            if (frame == 0) {
                started = start;
            }
            for (int i = 0; i < count; ++i) {
                auto& host = *hosts[i];
                const auto before = host.d2d_generation;
                const auto result = host.render(host.window, client);
                if (result != OK) {
                    return result;
                }
                if (frame >= 0 && before != host.d2d_generation) {
                    ++rebuilds;
                }
            }
            const auto submitted = Clock::now();
            if (frame >= 0) {
                calls += allocations - before_calls;
                bytes += allocated_bytes - before_bytes;
            }
            if (FAILED(DwmFlush())) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            const auto end = Clock::now();
            if (frame >= 0) {
                using Ms = std::chrono::duration<double, std::milli>;
                submit[frame] = Ms(submitted - start).count();
                flushed[frame] = Ms(end - start).count();
                wall_ms = Ms(end - started).count();
            }
            if (frame == FRAMES - 1 && !cpu_time(end_cpu)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            return OK;
        }

        void report() noexcept {
            std::sort(submit.begin(), submit.end());
            std::sort(flushed.begin(), flushed.end());
            constexpr int MID = FRAMES / 2 - 1;
            constexpr int P95 = FRAMES * 95 / 100 - 1;
            const double cpu_ms = (end_cpu - start_cpu) / 10000.0;
            std::printf(
                "%s,%s,%d,%d,%d,%llu,%llu,%d,%.3f,%.1f,%.3f,%.3f,%.3f,%.3f\n",
                cpu ? "cpu" : "native", immediate ? "immediate" : "normal",
                count, FRAMES, count * FRAMES, calls, bytes, rebuilds, cpu_ms,
                cpu_ms * 100.0 / wall_ms, submit[MID], submit[P95],
                flushed[MID], flushed[P95]);
        }
    };

    bool run(bool cpu, bool immediate, int count) {
        Bars bars[ROWS];
        Canvas canvases[ROWS];
        MainWindows window;
        Frame request;
        request.cpu = cpu;
        request.immediate = immediate;
        request.count = count;
        if (window.construct() != OK || window.set_size(400, 180) != OK) {
            return false;
        }
        const int height = HEIGHT * ROWS / count;
        for (int i = 0; i < count; ++i) {
            Control& control = cpu ? static_cast<Control&>(canvases[i])
                                   : static_cast<Control&>(bars[i]);
            if ((!cpu && bars[i].set_value(50) != OK) ||
                control.set_size({WIDTH, height}) != OK ||
                control.set_position({0, i * height}) != OK ||
                window.attach(control) != OK) {
                return false;
            }
            request.hosts[i] = Backend::get(control);
        }
        if (window.show() != OK) {
            return false;
        }
        for (request.frame = -5; request.frame < FRAMES; ++request.frame) {
            if (Backend::run(request.hosts[0], request) != OK) {
                return false;
            }
        }
        request.report();
        return window.close() == OK && window.destruct() == OK;
    }
}  // namespace

int main() {
    std::puts(
        "path,mode,targets,frames,draws,allocations,bytes,rebuilds,thread_cpu_"
        "ms,thread_cpu_pct,"
        "submit_p50_ms,submit_p95_ms,flush_p50_ms,flush_p95_ms");
    for (bool cpu : {false, true}) {
        for (bool immediate : {false, true}) {
            for (int count : {ROWS, 1}) {
                if (!run(cpu, immediate, count)) {
                    std::fprintf(stderr, "Presentation benchmark failed\n");
                    return 1;
                }
            }
        }
    }
}
