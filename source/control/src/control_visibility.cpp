// SPDX-License-Identifier: Apache-2.0

#include "control_backend.hpp"

namespace view_ferry {
    using namespace control_detail;

    ErrorCode Control::show() noexcept {
        Request request(&Backend::set_visibility);
        request.flag = true;
        return Backend::run(backend_, request);
    }

    ErrorCode Control::hide() noexcept {
        Request request(&Backend::set_visibility);
        return Backend::run(backend_, request);
    }

    ErrorCode Control::is_visible(bool& value) const noexcept {
        Request request(&Backend::query_visibility);
        const auto result = Backend::run(backend_, request);
        if (result == ErrorCode::SUCCESS) {
            value = request.flag;
        }
        return result;
    }

    ErrorCode Backend::set_visibility(Request& request) noexcept {
#ifdef VIEW_FERRY_X11
        if (visible == request.flag) {
            return ErrorCode::SUCCESS;
        }
#endif
        visible = request.flag;
#ifdef _WIN32
        if (window && ready) {
            ShowWindow(window, visible ? SW_SHOWNA : SW_HIDE);
            if (window && !IsWindowVisible(window)) {
                release_subtree_focus(window);
            }
        }
#elif defined(VIEW_FERRY_X11)
        if (owner && ready && !destroying && !visible) {
            owner->cancel_subtree_input(*this);
        }
        repaint();
#endif
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (owner) {
            return owner->publish_property(*this, "visible",
                                           visible ? "true" : "false");
        }
#endif
        return ErrorCode::SUCCESS;
    }

    ErrorCode Backend::query_visibility(Request& request) noexcept {
        request.flag = visible;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
