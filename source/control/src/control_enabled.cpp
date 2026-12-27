// SPDX-License-Identifier: Apache-2.0

#include "control_backend.hpp"

namespace view_ferry {
    using namespace control_detail;

    ErrorCode Control::enable() noexcept {
        Request request(&Backend::set_enabled);
        request.flag = true;
        return Backend::run(backend_, request);
    }

    ErrorCode Control::disable() noexcept {
        Request request(&Backend::set_enabled);
        return Backend::run(backend_, request);
    }

    ErrorCode Control::is_enabled(bool& value) const noexcept {
        Request request(&Backend::query_enabled);
        const auto result = Backend::run(backend_, request);
        if (result == ErrorCode::SUCCESS) {
            value = request.flag;
        }
        return result;
    }

    ErrorCode Backend::set_enabled(Request& request) noexcept {
#ifdef VIEW_FERRY_X11
        if (enabled == request.flag) {
            return ErrorCode::SUCCESS;
        }
#endif
        enabled = request.flag;
#ifdef _WIN32
        if (window) {
            EnableWindow(window, enabled);
            if (window && !IsWindowEnabled(window)) {
                release_subtree_focus(window);
            }
        }
#elif defined(VIEW_FERRY_X11)
        if (owner && ready && !destroying && !enabled) {
            owner->cancel_subtree_input(*this);
        }
        repaint();
#endif
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (owner) {
            return owner->publish_property(*this, "enabled",
                                           enabled ? "true" : "false");
        }
#endif
        return ErrorCode::SUCCESS;
    }

    ErrorCode Backend::query_enabled(Request& request) noexcept {
        request.flag = enabled;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
