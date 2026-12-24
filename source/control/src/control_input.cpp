// SPDX-License-Identifier: Apache-2.0

#include "control_backend.hpp"

namespace view_ferry {
    using namespace control_detail;

    ErrorCode Control::focus() noexcept {
        Request request(&Backend::set_focus);
        return Backend::run(backend_, request);
    }

    ErrorCode Control::is_focused(bool& focused) const noexcept {
        Request request(&Backend::query_focus);
        const auto result = Backend::run(backend_, request);
        if (result == ErrorCode::SUCCESS) {
            focused = request.flag;
        }
        return result;
    }

    ErrorCode Backend::set_focus(Request&) noexcept {
#ifdef _WIN32
        if (accepts_input()) {
            SetFocus(window);
            return GetFocus() == window ? ErrorCode::SUCCESS
                                        : ErrorCode::WINDOW_OPERATION_FAILED;
        }
#elif defined(VIEW_FERRY_X11)
        if (accepts_input()) {
            return owner->focus(this);
        }
#endif
        return ErrorCode::INVALID_STATE;
    }

    ErrorCode Backend::query_focus(Request& request) noexcept {
#ifdef _WIN32
        request.flag = window && GetFocus() == window;
#elif defined(VIEW_FERRY_X11)
        request.flag = accepts_input() && owner->focused(*this);
#else
        request.flag = false;
#endif
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
