// SPDX-License-Identifier: Apache-2.0

#include <climits>
#include <memory>
#include <new>

#include "../button_impl.hpp"

namespace view_ferry {
    ErrorCode Button::Impl::paint(Control& control, HDC dc,
                                  const RECT& client) noexcept {
        const auto& state = *static_cast<Button&>(control).impl_;
        const bool enabled = state.host.enabled;
        const bool down = state.press == Press::MOUSE
                              ? state.hovered
                              : state.press != Press::NONE;
        RECT bounds = client;
        const UINT flags = DFCS_BUTTONPUSH | (enabled ? 0 : DFCS_INACTIVE) |
                           (down ? DFCS_PUSHED : 0) |
                           (enabled && state.hovered ? DFCS_HOT : 0);
        if (!DrawFrameControl(dc, &bounds, DFC_BUTTON, flags)) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        if (state.active() && client.right > 8 && client.bottom > 8) {
            RECT focus = client;
            InflateRect(&focus, -4, -4);
            DrawFocusRect(dc, &focus);
        }
        if (state.label.empty() || client.right <= 12 || client.bottom <= 6) {
            return ErrorCode::SUCCESS;
        }
        if (state.label.size() > INT_MAX) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const int length = static_cast<int>(state.label.size());
        std::unique_ptr<wchar_t[]> text(new (std::nothrow) wchar_t[length]);
        if (!text) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const int count =
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                state.label.data(), length, text.get(), length);
        if (!count) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        RECT label = client;
        InflateRect(&label, -6, -3);
        if (down) {
            OffsetRect(&label, 1, 1);
        }
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(enabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
        SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
        return DrawTextW(dc, text.get(), count, &label,
                         DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX |
                             DT_END_ELLIPSIS)
                   ? ErrorCode::SUCCESS
                   : ErrorCode::WINDOW_OPERATION_FAILED;
    }
}  // namespace view_ferry
