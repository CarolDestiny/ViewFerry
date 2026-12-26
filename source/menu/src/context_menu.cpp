// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/context_menu.hpp>

namespace view_ferry {
    ErrorCode ContextMenu::show(Control&, ControlPosition,
                                const std::vector<MenuItem>&,
                                std::string&) noexcept {
        return ErrorCode::INVALID_STATE;
    }
}  // namespace view_ferry
