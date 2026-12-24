// SPDX-License-Identifier: Apache-2.0

// MinGW's commctrl.h requires the Win32 declarations.
// clang-format off
#include <windows.h>
#include <commctrl.h>
// clang-format on

#include "../list_view_impl.hpp"

namespace view_ferry {
    namespace {
        UINT refresh_message() noexcept {
            static const UINT message =
                RegisterWindowMessageW(L"ViewFerry.ListView.Refresh");
            return message;
        }

        constexpr UINT_PTR SUBCLASS_ID = 1;
    }  // namespace

    ErrorCode ListView::Impl::attach_notifications() noexcept {
        if (refresh_message() == 0 ||
            !SetWindowSubclass(host.window, refresh_window, SUBCLASS_ID,
                               reinterpret_cast<DWORD_PTR>(this))) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        std::lock_guard<std::mutex> lock(notification_mutex_);
        notification_window_ = host.window;
        return ErrorCode::SUCCESS;
    }

    void ListView::Impl::detach_notifications() noexcept {
        std::lock_guard<std::mutex> lock(notification_mutex_);
        notification_window_ = nullptr;
        refresh_posted_ = false;
    }

    void ListView::Impl::on_model_change(const ModelChange&) noexcept {
        std::lock_guard<std::mutex> lock(notification_mutex_);
        needs_reload_ = true;
        if (notification_window_ && !refresh_posted_) {
            // Model writers never wait for the UI thread. It may be
            // replacing the model and waiting for this callback to return.
            refresh_posted_ = PostMessageW(notification_window_,
                                           refresh_message(), 0, 0) != 0;
        }
    }

    LRESULT CALLBACK ListView::Impl::refresh_window(
        HWND window, UINT message, WPARAM w, LPARAM l, UINT_PTR id,
        DWORD_PTR reference) noexcept {
        if (message == WM_NCDESTROY) {
            RemoveWindowSubclass(window, refresh_window, id);
        } else if (message == refresh_message()) {
            auto& state = *reinterpret_cast<Impl*>(reference);
            {
                std::lock_guard<std::mutex> lock(state.notification_mutex_);
                if (state.notification_window_ != window) {
                    return 0;
                }
                state.refresh_posted_ = false;
            }
            if (state.host.owner && state.host.ready &&
                !state.host.destroying) {
                control_detail::Host::Activity activity(*state.host.owner);
                SelectionChange change(state);
                (void)state.reload(false);
            }
            return 0;
        }
        return DefSubclassProc(window, message, w, l);
    }
}  // namespace view_ferry
