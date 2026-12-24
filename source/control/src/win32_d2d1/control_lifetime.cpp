// SPDX-License-Identifier: Apache-2.0

#include "../control_backend.hpp"

namespace view_ferry {
    namespace control_detail {
        namespace {
            constexpr wchar_t CLASS_NAME[] = L"ViewFerry.Control";
        }

        ErrorCode Backend::attach(Host& host, HWND parent_window,
                                  Backend* logical_parent) noexcept {
            const auto instance = GetModuleHandleW(nullptr);
            WNDCLASSEXW cls = {};
            cls.cbSize = sizeof(cls);
            cls.hInstance = instance;
            cls.lpfnWndProc = window_proc;
            cls.lpszClassName = CLASS_NAME;
            cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
            // Clear the native child surface before D2D draws rounded shapes.
            // Without a class background, pixels outside a shape retain the
            // default black render-target contents.
            cls.hbrBackground = static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
            cls.style = CS_HREDRAW | CS_VREDRAW;
            if (!RegisterClassExW(&cls) &&
                (GetLastError() != ERROR_CLASS_ALREADY_EXISTS ||
                 !GetClassInfoExW(instance, CLASS_NAME, &cls) ||
                 cls.lpfnWndProc != window_proc)) {
                return ErrorCode::WINDOW_CLASS_REGISTRATION_FAILED;
            }
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (owner) {
                    return ErrorCode::INVALID_STATE;
                }
                ++generation;
                owner = &host;
                parent = logical_parent;
            }
            const DWORD style = WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN |
                                (control.on_tab_stop() ? WS_TABSTOP : 0) |
                                (enabled ? 0 : WS_DISABLED);
            window = CreateWindowExW(0, CLASS_NAME, L"", style, position.x,
                                     position.y, size.width, size.height,
                                     parent_window, nullptr, instance, this);
            if (!window) {
                unbind();
                return ErrorCode::WINDOW_CREATION_FAILED;
            }
            const auto result = control.on_create();
            if (result != ErrorCode::SUCCESS) {
                if (!DestroyWindow(window)) {
                    return ErrorCode::DESTRUCTION_FAILED;
                }
                return result;
            }
            ready = true;
            if (visible) {
                ShowWindow(window, SW_SHOWNA);
            }
            return ErrorCode::SUCCESS;
        }

        ErrorCode Backend::detach(Host& host, std::uint64_t expected) noexcept {
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (owner != &host || generation != expected || destroying) {
                    return ErrorCode::INVALID_STATE;
                }
            }
            return DestroyWindow(window) ? ErrorCode::SUCCESS
                                         : ErrorCode::DESTRUCTION_FAILED;
        }

        void Backend::unbind() noexcept {
            release_d2d();
            std::lock_guard<std::mutex> lock(mutex);
            window = nullptr;
            ready = false;
            destroying = false;
            tracking_mouse = false;
            shift_down = false;
            control_down = false;
            pending_high_surrogate = 0;
            owner = nullptr;
            parent = nullptr;
        }

        ErrorCode Backend::dispatch(Host& host, Request& request) noexcept {
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (owner != &host || generation != request.generation ||
                    destroying || !window) {
                    return ErrorCode::INVALID_STATE;
                }
            }
            Host::Activity guard(host);
            return (this->*request.handler)(request);
        }
    }  // namespace control_detail
}  // namespace view_ferry
