// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <thread>
#include <view_ferry/main_windows.hpp>

#include "../src/win32_d2d1/win32_message_ids.hpp"

namespace {
    using namespace view_ferry;
    constexpr auto ok = ErrorCode::SUCCESS;

    template <typename Predicate>
    bool wait_until(Predicate ready) noexcept {
        const auto start = GetTickCount();
        while (!ready()) {
            if (GetTickCount() - start > 2000) return false;
            std::this_thread::yield();
        }
        return true;
    }

    bool command_pending() noexcept {
        MSG message = {};
        constexpr auto id = main_windows_detail::DISPATCH_COMMAND;
        return PeekMessageW(&message, HWND(-1), id, id, PM_NOREMOVE) != FALSE;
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
        std::atomic<int> downs{0};
        std::atomic<int> ups{0};
        std::atomic<int> moves{0};
        std::atomic<int> keys{0};

        ErrorCode on_create() noexcept override {
            ++creates;
            thread = GetCurrentThreadId();
            bool attached = false;
            if (is_attached(attached) != ok || !attached ||
                parent->detach(*this) != ErrorCode::INVALID_STATE ||
                parent->close() != ErrorCode::INVALID_STATE ||
                other->show() != ErrorCode::INVALID_STATE)
                valid = false;
            return fail ? ErrorCode::INVALID_ARGUMENT : ok;
        }
        void on_destroy() noexcept override {
            if (thread != GetCurrentThreadId()) valid = false;
            ++destroys;
            if (check_detach) {
                check_detach = false;
                // Leave the worker's request queued until WM_NCDESTROY.
                queue_during_detach = true;
                if (!wait_until(command_pending)) valid = false;
            }
        }
        void on_draw(const ControlDrawEvent& event) noexcept override {
            if (event.size.width > 0 && event.size.height > 0) ++paints;
        }
        void on_mouse_down(const MouseEvent& event) noexcept override {
            bool enabled = false;
            if (thread != GetCurrentThreadId() || is_enabled(enabled) != ok ||
                !enabled || event.button != MouseButton::LEFT ||
                event.position.x != 7 || event.position.y != 9)
                valid = false;
            ++downs;
        }
        void on_mouse_move(const MouseEvent& event) noexcept override {
            if (event.position.x == -4 && event.button == MouseButton::NONE)
                ++moves;
        }
        void on_mouse_up(const MouseEvent& event) noexcept override {
            if (event.button == MouseButton::LEFT) ++ups;
        }
        void on_key_down(const KeyEvent& event) noexcept override {
            if (event.key == VK_SPACE && event.repeat) ++keys;
            if (event.key == VK_RETURN) {
                inside_key_callback = true;
                bool visible = true;
                if (!wait_until(command_pending) ||
                    is_visible(visible) != ErrorCode::WINDOW_CLOSING ||
                    !visible)
                    valid = false;
            }
        }
        void on_key_up(const KeyEvent& event) noexcept override {
            if (event.key == VK_SPACE && !event.repeat) ++keys;
        }
    };

    BOOL CALLBACK find_child(HWND parent, LPARAM data) {
        auto child =
            FindWindowExW(parent, nullptr, L"ViewFerry.Control", nullptr);
        if (!child) return TRUE;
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
    VF_CHECK(a.construct() == ok && b.construct() == ok);
    VF_CHECK(control.set_position({10, 12}) == ok);
    VF_CHECK(control.set_size({100, 30}) == ok);
    VF_CHECK(control.hide() == ok && control.disable() == ok);
    control.fail = true;
    VF_CHECK(a.attach(control) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(!child_on(control.thread) && control.is_attached(flag) == ok &&
             !flag);
    VF_CHECK(control.destroys == 0 && control.valid);
    control.fail = false;
    VF_CHECK(a.attach(control) == ok && control.valid);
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
    VF_CHECK(control.enable() == ok && IsWindowEnabled(child));
    VF_CHECK(control.show() == ok && control.is_visible(flag) == ok && flag);
    VF_CHECK(!IsWindowVisible(child) && a.show() == ok &&
             IsWindowVisible(child));
    VF_CHECK(control.set_position({24, 32}) == ok);
    VF_CHECK(control.set_size({110, 44}) == ok);
    VF_CHECK(control.set_size({0, 0}) == ErrorCode::INVALID_ARGUMENT);
    POINT point = {};
    RECT rect = {};
    MapWindowPoints(child, GetParent(child), &point, 1);
    VF_CHECK(point.x == 24 && point.y == 32);
    VF_CHECK(GetClientRect(child, &rect) && rect.right == 110 &&
             rect.bottom == 44);
    InvalidateRect(child, nullptr, FALSE);
    SendMessageW(child, WM_PAINT, 0, 0);
    VF_CHECK(control.paints > 0);
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(7, 9));
    SendMessageW(child, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(-4, 9));
    SendMessageW(child, WM_LBUTTONUP, 0, MAKELPARAM(7, 9));
    SendMessageW(child, WM_KEYDOWN, VK_SPACE, 1L << 30);
    SendMessageW(child, WM_KEYUP, VK_SPACE, 0);
    VF_CHECK(control.downs == 1 && control.moves == 1 && control.ups == 1);
    VF_CHECK(control.keys == 2 && control.valid);
    VF_CHECK(control.disable() == ok && !IsWindowEnabled(child));
    VF_CHECK(control.hide() == ok && !IsWindowVisible(child));
    control.check_detach = true;
    ErrorCode stale = ok;
    std::thread worker([&] {
        if (wait_until([&] { return control.queue_during_detach.load(); }))
            stale = control.set_size({500, 500});
    });
    const auto detached = a.detach(control);
    worker.join();
    VF_CHECK(detached == ok && !IsWindow(child));
    VF_CHECK(stale == ErrorCode::INVALID_STATE);
    VF_CHECK(control.destroys == 1 && control.is_attached(flag) == ok && !flag);
    VF_CHECK(a.detach(control) == ErrorCode::INVALID_STATE);
    control.parent = &b;
    control.other = &a;
    VF_CHECK(b.attach(control) == ok && control.thread != first_thread);
    VF_CHECK(a.close() == ok && !child_on(first_thread));
    child = child_on(control.thread);
    VF_CHECK(child && !IsWindowEnabled(child));
    ControlSize size = {};
    ControlPosition pos = {};
    VF_CHECK(control.size(size) == ok && size.width == 110 &&
             size.height == 44);
    VF_CHECK(control.position(pos) == ok && pos.x == 24 && pos.y == 32);
    VF_CHECK(control.is_enabled(flag) == ok && !flag);
    VF_CHECK(control.is_visible(flag) == ok && !flag);
    VF_CHECK(control.is_attached(flag) == ok && flag);
    VF_CHECK(b.close() == ok && !IsWindow(child));
    VF_CHECK(control.is_attached(flag) == ok && !flag);
    VF_CHECK(control.creates == 3 && control.destroys == 2 && control.valid);
    VF_CHECK(b.attach(control) == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(b.destruct() == ok && b.construct() == ok);
    VF_CHECK(control.enable() == ok && b.attach(control) == ok);
    child = child_on(control.thread);
    VF_CHECK(child && PostMessageW(child, WM_KEYDOWN, VK_RETURN, 0));
    VF_CHECK(wait_until([&] { return control.inside_key_callback.load(); }));
    VF_CHECK(b.destruct() == ok && !IsWindow(child));
    VF_CHECK(control.destroys == 3 && control.valid);
    VF_CHECK(control.is_attached(flag) == ok && !flag);
    return 0;
}
