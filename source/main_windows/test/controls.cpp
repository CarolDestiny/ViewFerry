// SPDX-License-Identifier: Apache-2.0

#include <windows.h>
#include <d2d1.h>
#include <wrl/client.h>

#include <atomic>
#include <cstdio>
#include <thread>
#include <view_ferry/main_windows.hpp>

#include "../../control/src/control_backend.hpp"
#include "../src/win32_d2d1/win32_message_ids.hpp"

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    template <typename Predicate>
    bool wait_until(Predicate ready) noexcept {
        const auto start = GetTickCount();
        while (!ready()) {
            if (GetTickCount() - start > 2000) {
                return false;
            }
            std::this_thread::yield();
        }
        return true;
    }

    bool command_pending() noexcept {
        MSG message = {};
        constexpr auto MESSAGE_ID = main_windows_detail::DISPATCH_COMMAND;
        // Requests may target the top-level window so they continue through
        // the native move/size modal loop. Inspect both thread and window
        // messages instead of limiting the probe to HWND == nullptr.
        return PeekMessageW(&message, nullptr, MESSAGE_ID, MESSAGE_ID,
                            PM_NOREMOVE) != FALSE;
    }

    struct Probe final : Control {
        MainWindows* parent = nullptr;
        MainWindows* other = nullptr;
        DWORD thread = 0;
        int creates = 0;
        int destroys = 0;
        bool fail = false;
        std::atomic<bool> queue_during_detach{false};
        std::atomic<bool> inside_key_callback{false};
        bool check_detach = false;
        std::atomic<bool> valid{true};
        std::atomic<int> paints{0};
        std::atomic<bool> request_next_frame{false};
        std::atomic<int> downs{0};
        std::atomic<int> ups{0};
        std::atomic<int> moves{0};
        std::atomic<int> keys{0};

        ErrorCode on_create() noexcept override {
            ++creates;
            thread = GetCurrentThreadId();
            bool attached = false;
            if (is_attached(attached) != OK || !attached ||
                parent->detach(*this) != ErrorCode::INVALID_STATE ||
                parent->close() != ErrorCode::INVALID_STATE ||
                other->show() != ErrorCode::INVALID_STATE) {
                valid = false;
            }
            return fail ? ErrorCode::INVALID_ARGUMENT : OK;
        }
        void on_destroy() noexcept override {
            if (thread != GetCurrentThreadId()) {
                valid = false;
            }
            ++destroys;
            if (check_detach) {
                check_detach = false;
                // Leave the worker's request queued until WM_NCDESTROY.
                queue_during_detach = true;
                if (!wait_until(command_pending)) {
                    valid = false;
                }
            }
        }
        void on_draw(const ControlDrawEvent& event) noexcept override {
            const auto bounds = event.context.bounds();
            if (thread != GetCurrentThreadId() ||
                event.context.fill_rect(bounds, {19, 71, 211, 255}) != OK) {
                valid = false;
            }
            if (event.size.width > 0 && event.size.height > 0 &&
                bounds.width == 110 && bounds.height == 44) {
                ++paints;
                if (request_next_frame.exchange(false) && invalidate() != OK) {
                    valid = false;
                }
            }
        }
        void on_draw_error(ErrorCode) noexcept override { valid = false; }
        void on_mouse_down(const MouseEvent& event) noexcept override {
            bool enabled = false;
            if (thread != GetCurrentThreadId() || is_enabled(enabled) != OK ||
                !enabled || event.button != MouseButton::LEFT ||
                event.position.x != 7 || event.position.y != 9) {
                valid = false;
            }
            ++downs;
        }
        void on_mouse_move(const MouseEvent& event) noexcept override {
            if (event.position.x == -4 && event.button == MouseButton::NONE) {
                ++moves;
            }
        }
        void on_mouse_up(const MouseEvent& event) noexcept override {
            if (event.button == MouseButton::LEFT) {
                ++ups;
            }
        }
        void on_key_down(const KeyEvent& event) noexcept override {
            if (event.key == VK_SPACE && event.repeat) {
                ++keys;
            }
            if (event.key == VK_RETURN) {
                inside_key_callback = true;
                bool visible = true;
                if (!wait_until(command_pending) ||
                    is_visible(visible) != ErrorCode::WINDOW_CLOSING ||
                    !visible) {
                    valid = false;
                }
            }
        }
        void on_key_up(const KeyEvent& event) noexcept override {
            if (event.key == VK_SPACE && !event.repeat) {
                ++keys;
            }
        }
    };

    struct NativeProbe final : Control {
        NativeProbe() noexcept {
            auto* host = control_detail::Backend::get(*this);
            if (host) {
                host->native_paint = &paint;
            }
        }

        std::atomic<int> phase{1};
        DWORD thread = 0;

        ErrorCode on_create() noexcept override {
            thread = GetCurrentThreadId();
            return ErrorCode::SUCCESS;
        }

        static ErrorCode paint(Control& control,
                               ID2D1HwndRenderTarget& target,
                               const RECT& client) noexcept {
            auto& probe = static_cast<NativeProbe&>(control);
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            const auto color = probe.phase == 1
                                   ? D2D1::ColorF(0xD946EF)
                                   : D2D1::ColorF(0x2563EB);
            if (FAILED(target.CreateSolidColorBrush(
                    color, brush.GetAddressOf()))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            target.FillRectangle(
                D2D1::RectF(static_cast<float>(client.left),
                            static_cast<float>(client.top),
                            static_cast<float>(client.right),
                            static_cast<float>(client.bottom)),
                brush.Get());
            return ErrorCode::SUCCESS;
        }
    };

    BOOL CALLBACK find_child(HWND parent, LPARAM data) {
        auto child =
            FindWindowExW(parent, nullptr, L"ViewFerry.Control", nullptr);
        if (!child) {
            return TRUE;
        }
        *reinterpret_cast<HWND*>(data) = child;
        return FALSE;
    }

    HWND child_on(DWORD thread) {
        HWND child = nullptr;
        EnumThreadWindows(thread, find_child, reinterpret_cast<LPARAM>(&child));
        return child;
    }
}  // namespace

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    Probe control;
    MainWindows a, b;
    control.parent = &a;
    control.other = &b;
    bool flag = true;
    VF_CHECK(a.attach(control) == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(a.construct() == OK && b.construct() == OK);
    VF_CHECK(control.set_position({10, 12}) == OK);
    VF_CHECK(control.set_size({100, 30}) == OK);
    VF_CHECK(control.hide() == OK && control.disable() == OK);
    control.fail = true;
    VF_CHECK(a.attach(control) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(!child_on(control.thread) && control.is_attached(flag) == OK &&
             !flag);
    VF_CHECK(control.destroys == 0 && control.valid);
    control.fail = false;
    VF_CHECK(a.attach(control) == OK && control.valid);
    VF_CHECK(a.attach(control) == ErrorCode::INVALID_STATE);
    VF_CHECK(b.attach(control) == ErrorCode::INVALID_STATE);
    VF_CHECK(b.detach(control) == ErrorCode::INVALID_STATE);
    const auto first_thread = control.thread;
    auto child = child_on(first_thread);
    VF_CHECK(child && (GetWindowLongPtrW(child, GWL_STYLE) & WS_CHILD));
    VF_CHECK(first_thread != GetCurrentThreadId());
    VF_CHECK(GetWindowThreadProcessId(child, nullptr) == first_thread);
    VF_CHECK(GetWindowThreadProcessId(GetParent(child), nullptr) ==
             first_thread);
    VF_CHECK(!IsWindowEnabled(child) && !IsWindowVisible(child));
    VF_CHECK(control.focus() == ErrorCode::INVALID_STATE);
    VF_CHECK(control.enable() == OK && IsWindowEnabled(child));
    VF_CHECK(control.show() == OK && control.is_visible(flag) == OK && flag);
    VF_CHECK(!IsWindowVisible(child) && a.show() == OK &&
             IsWindowVisible(child));
    VF_CHECK(control.focus() == OK && control.is_focused(flag) == OK && flag);
    VF_CHECK(control.set_position({24, 32}) == OK);
    VF_CHECK(control.set_size({110, 44}) == OK);
    VF_CHECK(control.set_size({0, 0}) == ErrorCode::INVALID_ARGUMENT);
    POINT point = {};
    RECT rect = {};
    MapWindowPoints(child, GetParent(child), &point, 1);
    VF_CHECK(point.x == 24 && point.y == 32);
    VF_CHECK(GetClientRect(child, &rect) && rect.right == 110 &&
             rect.bottom == 44);
    const int paints = control.paints.load();
    control.request_next_frame = true;
    VF_CHECK(control.invalidate() == OK);
    VF_CHECK(wait_until([&] { return control.paints >= paints + 2; }));
    SendMessageW(child, WM_PAINT, 0, 0);
    VF_CHECK(!control.request_next_frame && control.valid);
    HDC dc = GetDC(child);
    VF_CHECK(dc != nullptr);
    const COLORREF pixel = GetPixel(dc, 0, 0);
    ReleaseDC(child, dc);
    VF_CHECK(pixel == RGB(19, 71, 211));
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(7, 9));
    SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(-4, 9));
    SendMessageW(child, WM_LBUTTONUP, 0, MAKELPARAM(7, 9));
    SendMessageW(child, WM_KEYDOWN, VK_SPACE, 1L << 30);
    SendMessageW(child, WM_KEYUP, VK_SPACE, 0);
    VF_CHECK(control.downs == 1 && control.moves == 1 && control.ups == 1);
    VF_CHECK(control.keys == 2 && control.valid);
    VF_CHECK(control.disable() == OK && !IsWindowEnabled(child));
    VF_CHECK(control.hide() == OK && !IsWindowVisible(child));
    control.check_detach = true;
    ErrorCode stale = OK;
    std::thread worker([&] {
        if (wait_until([&] { return control.queue_during_detach.load(); })) {
            stale = control.set_size({500, 500});
        }
    });
    const auto detached = a.detach(control);
    worker.join();
    VF_CHECK(detached == OK && !IsWindow(child));
    VF_CHECK(stale == ErrorCode::INVALID_STATE);
    VF_CHECK(control.destroys == 1 && control.is_attached(flag) == OK && !flag);
    VF_CHECK(a.detach(control) == ErrorCode::INVALID_STATE);
    control.parent = &b;
    control.other = &a;
    VF_CHECK(b.attach(control) == OK && control.thread != first_thread);
    VF_CHECK(a.close() == OK && !child_on(first_thread));
    child = child_on(control.thread);
    VF_CHECK(child && !IsWindowEnabled(child));
    ControlSize size = {};
    ControlPosition pos = {};
    VF_CHECK(control.size(size) == OK && size.width == 110 &&
             size.height == 44);
    VF_CHECK(control.position(pos) == OK && pos.x == 24 && pos.y == 32);
    VF_CHECK(control.is_enabled(flag) == OK && !flag);
    VF_CHECK(control.is_visible(flag) == OK && !flag);
    VF_CHECK(control.is_attached(flag) == OK && flag);
    VF_CHECK(b.close() == OK && !IsWindow(child));
    VF_CHECK(control.is_attached(flag) == OK && !flag);
    VF_CHECK(control.creates == 3 && control.destroys == 2 && control.valid);
    VF_CHECK(b.attach(control) == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(b.destruct() == OK && b.construct() == OK);
    VF_CHECK(control.enable() == OK && b.attach(control) == OK);
    VF_CHECK(b.show() == OK && control.show() == OK && control.focus() == OK);
    child = child_on(control.thread);
    VF_CHECK(child && PostMessageW(child, WM_KEYDOWN, VK_RETURN, 0));
    VF_CHECK(wait_until([&] { return control.inside_key_callback.load(); }));
    VF_CHECK(b.destruct() == OK && !IsWindow(child));
    VF_CHECK(control.destroys == 3 && control.valid);
    VF_CHECK(control.is_attached(flag) == OK && !flag);

    // A partial invalidation must not repaint pixels outside its dirty
    // rectangle. This exercises the Win32 + Direct2D clip seam directly.
    NativeProbe native;
    MainWindows clip_window;
    VF_CHECK(clip_window.construct() == OK && clip_window.attach(native) == OK &&
             native.set_size({80, 40}) == OK && clip_window.set_size(80, 40) == OK &&
             clip_window.show() == OK &&
             native.show() == OK);
    auto native_child = child_on(native.thread);
    VF_CHECK(native_child != nullptr);
    SendMessageW(native_child, WM_PAINT, 0, 0);
    HDC native_dc = GetDC(native_child);
    VF_CHECK(native_dc != nullptr);
    const auto old_outside = GetPixel(native_dc, 40, 20);
    ReleaseDC(native_child, native_dc);
    native.phase = 2;
    RECT dirty = {0, 0, 8, 8};
    VF_CHECK(InvalidateRect(native_child, &dirty, FALSE));
    SendMessageW(native_child, WM_PAINT, 0, 0);
    native_dc = GetDC(native_child);
    VF_CHECK(native_dc != nullptr);
    const auto new_inside = GetPixel(native_dc, 2, 2);
    const auto new_outside = GetPixel(native_dc, 40, 20);
    ReleaseDC(native_child, native_dc);
    VF_CHECK(old_outside == RGB(217, 70, 239));
    VF_CHECK(new_inside == RGB(37, 99, 235));
    VF_CHECK(new_outside == old_outside);
    const auto native_parent = GetParent(native_child);
    VF_CHECK(native_parent != nullptr);
    RECT proposed = {};
    VF_CHECK(GetWindowRect(native_parent, &proposed));
    SendMessageW(native_parent, WM_DPICHANGED, MAKELPARAM(144, 144),
                 reinterpret_cast<LPARAM>(&proposed));
    // The DPI handler must schedule the full paint itself.
    SendMessageW(native_child, WM_PAINT, 0, 0);
    native_dc = GetDC(native_child);
    VF_CHECK(native_dc != nullptr);
    const auto dpi_pixel = GetPixel(native_dc, 40, 20);
    ReleaseDC(native_child, native_dc);
    VF_CHECK(dpi_pixel == RGB(37, 99, 235));
    VF_CHECK(clip_window.close() == OK && clip_window.destruct() == OK);
    return 0;
}
