// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MENU_ITEMS_HPP_
#define VIEW_FERRY_MENU_ITEMS_HPP_

#include <vector>
#include <view_ferry/menu.hpp>

namespace view_ferry {
    namespace menu_detail {
        bool valid_items(const std::vector<MenuItem>& items) noexcept;
    }  // namespace menu_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_MENU_ITEMS_HPP_
