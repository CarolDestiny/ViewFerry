// SPDX-License-Identifier: Apache-2.0

#include <windows.h>
#include <windowsx.h>

#include "../control_backend.hpp"

namespace view_ferry {
    namespace control_detail {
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

        LRESULT Backend::handle_message(HWND hwnd, UINT message, WPARAM w,
                                        LPARAM l) noexcept {
            const ControlPosition point = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            switch (message) {
                case WM_PAINT:
                    paint(hwnd);
                    return 0;
                case WM_SETFOCUS:
                    InvalidateRect(hwnd, nullptr, FALSE);
                    control.on_focus_gained();
                    return 0;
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
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    break;
                case WM_CAPTURECHANGED:
                    control.on_mouse_capture_lost();
                    return 0;
                case WM_MOUSELEAVE:
                    if (tracking_mouse) {
                        tracking_mouse = false;
                        control.on_mouse_leave();
                    }
                    return 0;
                case WM_MOUSEMOVE:
                    if (enabled) {
                        track_pointer(point);
                        control.on_mouse_move({point, MouseButton::NONE});
                    }
                    return 0;
                case WM_LBUTTONDOWN:
                case WM_MBUTTONDOWN:
                case WM_RBUTTONDOWN:
                    if (enabled) {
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
                    if (enabled) {
                        control.on_mouse_up({point, message == WM_LBUTTONUP
                                                        ? MouseButton::LEFT
                                                    : message == WM_MBUTTONUP
                                                        ? MouseButton::MIDDLE
                                                        : MouseButton::RIGHT});
                    }
                    return 0;
                case WM_KEYDOWN:
                    if (enabled) {
                        control.on_key_down(
                            {static_cast<unsigned>(w), (l & (1L << 30)) != 0});
                    }
                    return 0;
                case WM_KEYUP:
                    if (enabled) {
                        control.on_key_up({static_cast<unsigned>(w), false});
                    }
                    return 0;
                case WM_CHAR: {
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
                            ((static_cast<std::uint32_t>(pending_high_surrogate) -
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
            }
            return DefWindowProcW(hwnd, message, w, l);
        }
    }  // namespace control_detail
}  // namespace view_ferry
