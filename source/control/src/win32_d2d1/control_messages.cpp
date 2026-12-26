// SPDX-License-Identifier: Apache-2.0

#include <windows.h>
#include <windowsx.h>
#include <imm.h>

#include <memory>
#include <new>
#include <string>

#include "../control_backend.hpp"

namespace view_ferry {
    namespace control_detail {
        namespace {
            HWND wheel_target(HWND receiver, LPARAM coordinates) noexcept {
                // Stay within this top-level window. Recompute client
                // coordinates at each viewport so clipped content cannot win.
                const auto root = GetAncestor(receiver, GA_ROOT);
                HWND target = root;
                while (target) {
                    POINT pt = {GET_X_LPARAM(coordinates),
                                GET_Y_LPARAM(coordinates)};
                    if (!ScreenToClient(target, &pt)) {
                        break;
                    }
                    const auto child = ChildWindowFromPointEx(
                        target, pt,
                        CWP_SKIPINVISIBLE | CWP_SKIPDISABLED |
                            CWP_SKIPTRANSPARENT);
                    if (!child || child == target ||
                        GetWindowThreadProcessId(child, nullptr) !=
                            GetCurrentThreadId()) {
                        break;
                    }
                    target = child;
                }
                // Outside the tree, preserve delivery to the original control.
                return target == root ? receiver : target;
            }

            bool read_ime_string(HIMC context, DWORD index,
                                 std::string& result) noexcept {
                const LONG bytes =
                    ImmGetCompositionStringW(context, index, nullptr, 0);
                if (bytes < 0 ||
                    (bytes % static_cast<LONG>(sizeof(wchar_t))) != 0) {
                    return false;
                }
                const auto length =
                    static_cast<std::size_t>(bytes) / sizeof(wchar_t);
                std::unique_ptr<wchar_t[]> wide;
                if (length != 0) {
                    wide.reset(new (std::nothrow) wchar_t[length]);
                    if (!wide) {
                        return false;
                    }
                    const LONG read = ImmGetCompositionStringW(
                        context, index, wide.get(), static_cast<DWORD>(bytes));
                    if (read != bytes) {
                        return false;
                    }
                }
                if (length == 0) {
                    result.clear();
                    return true;
                }
                const int required = WideCharToMultiByte(
                    CP_UTF8, WC_ERR_INVALID_CHARS, wide.get(),
                    static_cast<int>(length), nullptr, 0, nullptr, nullptr);
                if (required <= 0) {
                    return false;
                }
                try {
                    result.resize(static_cast<std::size_t>(required));
                } catch (...) {
                    return false;
                }
                const int written =
                    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
                                        wide.get(), static_cast<int>(length),
                                        &result[0], required, nullptr, nullptr);
                if (written != required) {
                    result.clear();
                    return false;
                }
                return true;
            }
        }  // namespace

        LRESULT CALLBACK Backend::window_proc(HWND hwnd, UINT message, WPARAM w,
                                              LPARAM l) noexcept {
            if (message == WM_NCCREATE) {
                const auto* create = reinterpret_cast<const CREATESTRUCTW*>(l);
                SetLastError(ERROR_SUCCESS);
                if (!SetWindowLongPtrW(
                        hwnd, GWLP_USERDATA,
                        reinterpret_cast<LONG_PTR>(create->lpCreateParams)) &&
                    GetLastError() != ERROR_SUCCESS) {
                    return FALSE;
                }
            }
            auto* self = reinterpret_cast<Backend*>(
                GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            if (!self) {
                return DefWindowProcW(hwnd, message, w, l);
            }
            if (message == WM_NCDESTROY) {
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
                const auto result = DefWindowProcW(hwnd, message, w, l);
                // A failed CreateWindowExW is rolled back by attach().
                if (self->window) {
                    self->unbind();
                }
                return result;
            }
            Host::Activity guard(*self->owner);
            if (message == WM_DESTROY) {
                self->destroying = true;
                if (self->ready) {
                    self->cancel_interaction();
                    self->control.on_destroy();
                }
                return 0;
            }
            // Only detachment or destruction of the parent closes a child.
            if (message == WM_CLOSE) {
                return 0;
            }
            if (!self->ready || self->destroying) {
                return DefWindowProcW(hwnd, message, w, l);
            }
            return self->handle_message(hwnd, message, w, l);
        }

        LRESULT Backend::route_wheel(Host& host, HWND hwnd, WPARAM w, LPARAM l,
                                     Backend* receiver) noexcept {
            const auto deliver = [&]() -> LRESULT {
                if (receiver && receiver->accepts_input()) {
                    Host::LayoutScope scope(host);
                    if (receiver->control.on_mouse_wheel(
                            GET_WHEEL_DELTA_WPARAM(w))) {
                        return 0;
                    }
                }
                return DefWindowProcW(hwnd, WM_MOUSEWHEEL, w, l);
            };
            // Hit-test once. Ancestors must continue bubbling an unconsumed
            // notch without redirecting it back into the same child.
            if (host.routing_wheel) {
                return deliver();
            }
            host.routing_wheel = true;
            const auto target = wheel_target(hwnd, l);
            const auto result = target == hwnd
                                    ? deliver()
                                    : SendMessageW(target, WM_MOUSEWHEEL, w, l);
            host.routing_wheel = false;
            return result;
        }

        void Backend::deliver_composition(const std::string* committed,
                                          const std::string* preview) noexcept {
            const auto serial = ++composition_generation;
            if (committed) {
                control.on_text_composition(
                    {TextCompositionPhase::COMMIT, *committed});
            }
            // A nested composition message or loss of focus supersedes this
            // preview, even if focus returned before the callback completed.
            if (preview && serial == composition_generation &&
                accepts_input()) {
                control.on_text_composition(
                    {TextCompositionPhase::UPDATE, *preview});
            }
        }

        LRESULT Backend::handle_message(HWND hwnd, UINT message, WPARAM w,
                                        LPARAM l) noexcept {
            const ControlPosition point = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            switch (message) {
                case WM_PAINT:
                    paint(hwnd);
                    return 0;
                case WM_ERASEBKGND:
                    // D2D paints the complete invalidated child surface.
                    // Avoid a second GDI erase before BeginPaint.
                    return 1;
                case WM_TIMER:
                    if (w == HOVER_TIMER) {
                        advance_hover();
                        return 0;
                    }
                    break;
                case WM_MOUSEWHEEL:
                    return route_wheel(*owner, hwnd, w, l, this);
                case WM_SETFOCUS: {
                    {
                        Host::LayoutScope scope(*owner);
                        for (auto* p = parent; p; p = p->parent) {
                            p->control.on_descendant_focus(control);
                        }
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    control.on_focus_gained();
                    return 0;
                }
                case WM_KILLFOCUS:
                    cancel_interaction();
                    InvalidateRect(hwnd, nullptr, FALSE);
                    control.on_focus_lost();
                    return 0;
                case WM_CANCELMODE:
                    cancel_interaction();
                    break;
                case WM_SHOWWINDOW:
                case WM_ENABLE:
                    if (!w) {
                        cancel_interaction();
                        const auto focus = GetFocus();
                        const auto capture = GetCapture();
                        if (IsChild(hwnd, focus)) {
                            SendMessageW(focus, WM_CANCELMODE, 0, 0);
                        }
                        if (capture != focus && IsChild(hwnd, capture)) {
                            SendMessageW(capture, WM_CANCELMODE, 0, 0);
                        }
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    break;
                case WM_SIZE:
                    owner->on_control_resized(*this);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                case WM_DPICHANGED:
                    release_d2d();
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                case WM_CAPTURECHANGED:
                    control.on_mouse_capture_lost();
                    return 0;
                case WM_MOUSELEAVE:
                    if (tracking_mouse) {
                        tracking_mouse = false;
                        animate_hover();
                        control.on_mouse_leave();
                    }
                    return 0;
                case WM_MOUSEMOVE:
                    if (accepts_input()) {
                        track_pointer(point);
                        control.on_mouse_move({point, MouseButton::NONE});
                    }
                    return 0;
                case WM_LBUTTONDOWN:
                case WM_MBUTTONDOWN:
                case WM_RBUTTONDOWN:
                    if (accepts_input()) {
                        control.on_mouse_down(
                            {point,
                             message == WM_LBUTTONDOWN   ? MouseButton::LEFT
                             : message == WM_MBUTTONDOWN ? MouseButton::MIDDLE
                                                         : MouseButton::RIGHT});
                    }
                    return 0;
                case WM_LBUTTONUP:
                case WM_MBUTTONUP:
                case WM_RBUTTONUP:
                    if (accepts_input()) {
                        control.on_mouse_up({point, message == WM_LBUTTONUP
                                                        ? MouseButton::LEFT
                                                    : message == WM_MBUTTONUP
                                                        ? MouseButton::MIDDLE
                                                        : MouseButton::RIGHT});
                        if (message == WM_RBUTTONUP && accepts_input() &&
                            contains(point)) {
                            control.on_context_menu({point, false});
                        }
                    }
                    return 0;
                case WM_CONTEXTMENU: {
                    // DefWindowProc can forward a child's unhandled request.
                    // Only the original control should offer its own menu.
                    if (!accepts_input() ||
                        (w && reinterpret_cast<HWND>(w) != hwnd)) {
                        break;
                    }
                    const bool keyboard = point.x == -1 && point.y == -1;
                    POINT local = {point.x, point.y};
                    if (!keyboard && !ScreenToClient(hwnd, &local)) {
                        break;
                    }
                    const ControlPosition anchor =
                        keyboard ? ControlPosition{0, 0}
                                 : ControlPosition{static_cast<int>(local.x),
                                                   static_cast<int>(local.y)};
                    if (control.on_context_menu({anchor, keyboard})) {
                        return 0;
                    }
                    break;
                }
                case WM_SYSKEYDOWN:
                case WM_KEYDOWN: {
                    const bool system = message == WM_SYSKEYDOWN;
                    const bool repeat = (l & (1L << 30)) != 0;
                    const bool alt = system && (l & (1L << 29)) != 0;
                    const bool menu_key =
                        w == VK_APPS ||
                        (w == VK_F10 &&
                         (shift_down || (GetKeyState(VK_SHIFT) & 0x8000)));
                    if (menu_key && !alt && accepts_input()) {
                        if (!repeat &&
                            control.on_context_menu({{0, 0}, true})) {
                            // The native menu loop may have consumed Shift-up.
                            shift_down = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                            return 0;
                        }
                        if (system && repeat) {
                            return 0;
                        }
                    }
                    if (system) {
                        break;
                    }
                    if (accepts_input()) {
                        if (w == VK_SHIFT || w == VK_LSHIFT || w == VK_RSHIFT) {
                            shift_down = true;
                        }
                        if (w == VK_CONTROL || w == VK_LCONTROL ||
                            w == VK_RCONTROL) {
                            control_down = true;
                        }
                        control.on_key_down(
                            {static_cast<unsigned>(w), repeat,
                             shift_down ||
                                 (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0,
                             control_down ||
                                 (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0});
                    }
                    return 0;
                }
                case WM_KEYUP:
                    if (accepts_input()) {
                        control.on_key_up(
                            {static_cast<unsigned>(w), false,
                             shift_down ||
                                 (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0,
                             control_down ||
                                 (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0});
                        if (w == VK_SHIFT || w == VK_LSHIFT || w == VK_RSHIFT) {
                            shift_down = false;
                        }
                        if (w == VK_CONTROL || w == VK_LCONTROL ||
                            w == VK_RCONTROL) {
                            control_down = false;
                        }
                    }
                    return 0;
                case WM_CHAR: {
                    if (!accepts_input()) {
                        return 0;
                    }
                    const auto unit = static_cast<wchar_t>(w);
                    if (unit >= 0xd800 && unit <= 0xdbff) {
                        pending_high_surrogate = unit;
                        return 0;
                    }
                    std::uint32_t code_point = unit;
                    if (unit >= 0xdc00 && unit <= 0xdfff) {
                        if (!pending_high_surrogate) {
                            return 0;
                        }
                        code_point =
                            0x10000u +
                            ((static_cast<std::uint32_t>(
                                  pending_high_surrogate) -
                              0xd800u)
                             << 10) +
                            (static_cast<std::uint32_t>(unit) - 0xdc00u);
                        pending_high_surrogate = 0;
                    } else if (pending_high_surrogate) {
                        pending_high_surrogate = 0;
                        control.on_text_input({0xfffdu});
                    }
                    if (code_point <= 0x10ffffu &&
                        !(code_point >= 0xd800u && code_point <= 0xdfffu)) {
                        control.on_text_input({code_point});
                    }
                    return 0;
                }
                case WM_IME_COMPOSITION: {
                    if (!accepts_input()) {
                        return 0;
                    }
                    HIMC context = ImmGetContext(hwnd);
                    if (!context) {
                        return 0;
                    }
                    // A commit may call application code that pumps the
                    // message queue. Capture both strings before releasing
                    // the IME context and entering either callback.
                    std::string committed, preview;
                    const bool commit =
                        (l & GCS_RESULTSTR) &&
                        read_ime_string(context, GCS_RESULTSTR, committed);
                    const bool update =
                        (l & GCS_COMPSTR) &&
                        read_ime_string(context, GCS_COMPSTR, preview);
                    ImmReleaseContext(hwnd, context);
                    deliver_composition(commit ? &committed : nullptr,
                                        update ? &preview : nullptr);
                    return 0;
                }
                case WM_IME_ENDCOMPOSITION: {
                    ++composition_generation;
                    const std::string empty;
                    control.on_text_composition(
                        {TextCompositionPhase::CANCEL, empty});
                    return 0;
                }
            }
            return DefWindowProcW(hwnd, message, w, l);
        }
    }  // namespace control_detail
}  // namespace view_ferry
