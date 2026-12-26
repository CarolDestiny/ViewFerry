// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_CONTEXT_MENU_HPP_
#define VIEW_FERRY_CONTEXT_MENU_HPP_

#include <string>
#include <vector>
#include <view_ferry/menu.hpp>

namespace view_ferry {
    class ContextMenu;
}  // namespace view_ferry

class view_ferry::ContextMenu {
public:
    // Call from the anchor's owning UI thread. Coordinates are client pixels.
    // On success the output is the selected ID or empty after dismissal.
    // On error the output is unchanged.
    static ErrorCode show(Control& anchor, ControlPosition position,
                          const std::vector<MenuItem>& items,
                          std::string& selected_id) noexcept;

private:
    ContextMenu() = delete;
};

#endif  // VIEW_FERRY_CONTEXT_MENU_HPP_
