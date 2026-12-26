// SPDX-License-Identifier: Apache-2.0

// The Common Controls header depends on declarations in windows.h.
// clang-format off
#include <windows.h>
#include <commctrl.h>
// clang-format on

#include <climits>
#include <view_ferry/context_menu.hpp>

#include "../menu_items.hpp"
#include "control_backend.hpp"

namespace view_ferry {
    namespace {
        class Popup {
        public:
            Popup() noexcept : handle_(CreatePopupMenu()) {}

            ~Popup() noexcept {
                if (handle_) {
                    DestroyMenu(handle_);
                }
            }

            Popup(const Popup&) = delete;
            Popup& operator=(const Popup&) = delete;

            HMENU handle() const noexcept { return handle_; }

        private:
            HMENU handle_;
        };

        // Watch the anchor and its ancestors for the duration of the native
        // modal loop. A hidden ancestor need not notify every child window.
        class PopupWatch {
        public:
            PopupWatch() noexcept = default;
            ~PopupWatch() noexcept {
                for (const auto window : windows_) {
                    if (window) {
                        RemoveWindowSubclass(window, window_proc, id());
                    }
                }
            }

            PopupWatch(const PopupWatch&) = delete;
            PopupWatch& operator=(const PopupWatch&) = delete;

            ErrorCode watch(HWND anchor, HWND root) noexcept {
                for (auto window = anchor; window;
                     window = GetAncestor(window, GA_PARENT)) {
                    try {
                        windows_.push_back(window);
                    } catch (...) {
                        return ErrorCode::OUT_OF_MEMORY;
                    }
                    if (!SetWindowSubclass(window, window_proc, id(), 0)) {
                        windows_.pop_back();
                        return ErrorCode::WINDOW_OPERATION_FAILED;
                    }
                    if (window == root) {
                        return ErrorCode::SUCCESS;
                    }
                }
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }

            bool cancelled() const noexcept { return cancelled_; }

        private:
            UINT_PTR id() const noexcept {
                return reinterpret_cast<UINT_PTR>(this);
            }

            void cancel() noexcept {
                if (!cancelled_) {
                    cancelled_ = true;
                    EndMenu();
                }
            }

            static LRESULT CALLBACK window_proc(HWND window, UINT message,
                                                WPARAM w, LPARAM l, UINT_PTR id,
                                                DWORD_PTR) noexcept {
                auto& watch = *reinterpret_cast<PopupWatch*>(id);
                switch (message) {
                    case WM_NCDESTROY:
                        // The HWND may be reused before the modal loop returns.
                        // Drop the hook before this window's lifetime ends.
                        RemoveWindowSubclass(window, window_proc, id);
                        for (auto& watched : watch.windows_) {
                            if (watched == window) {
                                watched = nullptr;
                                break;
                            }
                        }
                        watch.cancel();
                        break;
                    case WM_DESTROY:
                    case WM_KILLFOCUS:
                    case WM_CANCELMODE:
                        watch.cancel();
                        break;
                    case WM_SHOWWINDOW:
                    case WM_ENABLE:
                        if (!w) {
                            watch.cancel();
                        }
                        break;
                    case WM_SIZE:
                        if (w == SIZE_MINIMIZED) {
                            watch.cancel();
                        }
                        break;
                }
                return DefSubclassProc(window, message, w, l);
            }

            std::vector<HWND> windows_;
            bool cancelled_ = false;
        };

        bool in_modal_loop() noexcept {
            GUITHREADINFO state = {};
            state.cbSize = sizeof(state);
            constexpr DWORD MODAL_FLAGS = GUI_INMENUMODE | GUI_INMOVESIZE;
            return GetGUIThreadInfo(GetCurrentThreadId(), &state) &&
                   (state.flags & MODAL_FLAGS) != 0;
        }

        ErrorCode make_label(const std::string& text,
                             std::wstring& label) noexcept {
            // Input has already been checked for UTF-8 and embedded NUL.
            if (text.empty()) {
                return ErrorCode::SUCCESS;
            }
            if (text.size() > static_cast<std::size_t>(INT_MAX)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto length = static_cast<int>(text.size());
            const int count = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), length, nullptr, 0);
            if (!count) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            try {
                label.resize(count);
                if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                        text.data(), length, &label[0],
                                        count) != count) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                // MenuItem labels contain display text. Escape the mnemonic
                // marker so a label does not define a keyboard shortcut.
                for (auto amp = label.find(L'&'); amp != std::wstring::npos;
                     amp = label.find(L'&', amp + 2)) {
                    label.insert(amp, 1, L'&');
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return ErrorCode::SUCCESS;
        }

        ErrorCode populate(HMENU popup,
                           const std::vector<MenuItem>& items) noexcept {
            for (std::size_t i = 0; i < items.size(); ++i) {
                const auto& item = items[i];
                if (item.kind == MenuItemKind::SEPARATOR) {
                    if (!AppendMenuW(popup, MF_SEPARATOR, 0, nullptr)) {
                        return ErrorCode::WINDOW_OPERATION_FAILED;
                    }
                    continue;
                }
                std::wstring label;
                const auto status = make_label(item.text, label);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
                const UINT flags = MF_STRING | (item.enabled ? 0 : MF_GRAYED) |
                                   (item.checked ? MF_CHECKED : 0);
                if (!AppendMenuW(popup, flags, i + 1, label.c_str())) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
            }
            return ErrorCode::SUCCESS;
        }

        struct ShowRequest final : control_detail::ExtensionRequest {
            explicit ShowRequest(control_detail::Backend& backend) noexcept
                : backend(backend) {}

            control_detail::Backend& backend;
            DWORD caller = GetCurrentThreadId();
            ControlPosition client = {};
            std::vector<MenuItem> items;
            std::string selected_id;

            ErrorCode apply() noexcept override {
                // Attached requests arrive here on the owning UI thread.
                // A detached request executes under the backend mutex.
                if (caller != GetCurrentThreadId() || !backend.owner ||
                    backend.owner->layout_depth || !backend.accepts_input() ||
                    in_modal_loop()) {
                    return ErrorCode::INVALID_STATE;
                }
                const auto window = backend.window;
                const auto root = GetAncestor(window, GA_ROOT);
                POINT screen = {client.x, client.y};
                if (!root || !ClientToScreen(window, &screen)) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                if (IsIconic(root)) {
                    return ErrorCode::INVALID_STATE;
                }

                Popup popup;
                if (!popup.handle()) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                const auto populated = populate(popup.handle(), items);
                if (populated != ErrorCode::SUCCESS) {
                    return populated;
                }
                PopupWatch watch;
                const auto watched = watch.watch(window, root);
                if (watched != ErrorCode::SUCCESS) {
                    return watched;
                }

                const UINT align = GetSystemMetrics(SM_MENUDROPALIGNMENT)
                                       ? TPM_RIGHTALIGN
                                       : TPM_LEFTALIGN;
                const auto command = static_cast<unsigned>(
                    TrackPopupMenuEx(popup.handle(),
                                     align | TPM_TOPALIGN | TPM_RIGHTBUTTON |
                                         TPM_NONOTIFY | TPM_RETURNCMD,
                                     screen.x, screen.y, window, nullptr));
                if (command && command <= items.size() && !watch.cancelled() &&
                    backend.accepts_input()) {
                    auto& item = items[command - 1];
                    if (item.kind == MenuItemKind::COMMAND && item.enabled) {
                        selected_id.swap(item.id);
                    }
                }
                return ErrorCode::SUCCESS;
            }
        };
    }  // namespace

    ErrorCode ContextMenu::show(Control& anchor, ControlPosition position,
                                const std::vector<MenuItem>& items,
                                std::string& selected_id) noexcept {
        if (items.empty() || items.size() > static_cast<std::size_t>(INT_MAX) ||
            !menu_detail::valid_items(items)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        for (const auto& item : items) {
            if (item.kind == MenuItemKind::SUBMENU ||
                item.text.find('\0') != std::string::npos) {
                return ErrorCode::INVALID_ARGUMENT;
            }
        }

        auto* backend = control_detail::Backend::get(anchor);
        if (!backend) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        ShowRequest request(*backend);
        request.client = position;
        try {
            // Nested messages can change application state while the menu is
            // open. Its command IDs and enabled states come from this snapshot.
            request.items = items;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto status = control_detail::Backend::run(backend, request);
        if (status == ErrorCode::SUCCESS) {
            selected_id.swap(request.selected_id);
        }
        return status;
    }
}  // namespace view_ferry
