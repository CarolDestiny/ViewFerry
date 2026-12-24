// SPDX-License-Identifier: Apache-2.0

#include "control_backend.hpp"

namespace view_ferry {
    using namespace control_detail;

    ErrorCode Control::invalidate() noexcept {
        Request request(&Backend::invalidate);
        return Backend::run(backend_, request);
    }

    ErrorCode Backend::invalidate(Request&) noexcept {
#ifdef _WIN32
        if (window && ready) {
            if (painting) {
                repaint = true;
                return ErrorCode::SUCCESS;
            }
            return InvalidateRect(window, nullptr, FALSE)
                       ? ErrorCode::SUCCESS
                       : ErrorCode::WINDOW_OPERATION_FAILED;
        }
#elif defined(VIEW_FERRY_X11)
        if (owner && ready && !destroying) {
            repaint();
            return ErrorCode::SUCCESS;
        }
#endif
        return ErrorCode::INVALID_STATE;
    }
}  // namespace view_ferry
