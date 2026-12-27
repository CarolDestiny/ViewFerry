// SPDX-License-Identifier: Apache-2.0

#include <climits>

#include "../combo_box_impl.hpp"

namespace view_ferry {
    namespace {
        struct PopupMenu {
            HMENU handle = CreatePopupMenu();
            ~PopupMenu() noexcept {
                if (handle) {
                    DestroyMenu(handle);
                }
            }
        };
    }  // namespace

    ErrorCode ComboBox::Impl::to_wide(const std::string& value,
                                      std::wstring& result) noexcept {
        if (value.empty()) {
            result.clear();
            return ErrorCode::SUCCESS;
        }
        if (value.size() > static_cast<std::size_t>(INT_MAX)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto length = static_cast<int>(value.size());
        const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                              value.data(), length, nullptr, 0);
        if (count == 0) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        try {
            result.resize(static_cast<std::size_t>(count));
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                length, &result[0], count) != count) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        return ErrorCode::SUCCESS;
    }

    void ComboBox::Impl::cancel_popup() noexcept {
        if (popup_open && !popup_cancelled) {
            popup_cancelled = true;
            (void)EndMenu();
        }
    }

    ErrorCode ComboBox::Impl::open_popup() noexcept {
        if (popup_open || values.empty() || !host.accepts_input() ||
            GetFocus() != host.window) {
            return ErrorCode::INVALID_STATE;
        }
        if (values.size() >= static_cast<std::size_t>(UINT_MAX)) {
            return ErrorCode::INVALID_ARGUMENT;
        }

        PopupMenu menu;
        if (!menu.handle) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        for (std::size_t row = 0; row < values.size(); ++row) {
            std::wstring label;
            const auto converted = to_wide(values[row].text, label);
            if (converted != ErrorCode::SUCCESS) {
                return converted;
            }
            try {
                // Prevent item text from declaring Win32 menu accelerators.
                for (std::size_t amp = label.find(L'&');
                     amp != std::wstring::npos;
                     amp = label.find(L'&', amp + 2)) {
                    label.insert(amp, 1, L'&');
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            const auto command = static_cast<UINT>(row + 1);
            const UINT flags = MF_STRING | (row == index ? MF_CHECKED : 0) |
                               (values[row].enabled ? 0 : MF_GRAYED);
            if (!AppendMenuW(menu.handle, flags, command, label.c_str())) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
        }

        TPMPARAMS placement = {};
        placement.cbSize = sizeof(placement);
        if (!GetWindowRect(host.window, &placement.rcExclude)) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        clear_composition();
        popup_open = true;
        popup_cancelled = false;
        refresh();
        const UINT command = TrackPopupMenuEx(
            menu.handle,
            TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_NONOTIFY,
            placement.rcExclude.left, placement.rcExclude.bottom, host.window,
            &placement);
        // The native menu loop can consume modifier releases.
        host.shift_down = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        host.control_down = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        popup_open = false;
        refresh();
        if (popup_cancelled || command == 0 || !available(command - 1) ||
            !host.accepts_input() || GetFocus() != host.window) {
            return ErrorCode::SUCCESS;
        }
        return select_from_input(command - 1);
    }

    ErrorCode ComboBox::Impl::select_from_input(
        std::size_t next_index) noexcept {
        const auto previous = index;
        const auto result = select(next_index);
        if (result == ErrorCode::SUCCESS && previous != index) {
            owner.on_selection_edited(index);
        }
        return result;
    }

    void ComboBox::Impl::select_relative(bool forward) noexcept {
        if (values.empty()) {
            return;
        }
        const auto last = values.size() - 1;
        auto next = index == NO_SELECTION ? (forward ? last : 0) : index;
        for (std::size_t checked = 0; checked < values.size(); ++checked) {
            if (forward) {
                next = next == last ? 0 : next + 1;
            } else {
                next = next == 0 ? last : next - 1;
            }
            if (available(next)) {
                (void)select_from_input(next);
                return;
            }
        }
    }
}  // namespace view_ferry
