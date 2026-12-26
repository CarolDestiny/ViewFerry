// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MENU_BINDING_HPP_
#define VIEW_FERRY_MENU_BINDING_HPP_

#include <view_ferry/item_binding.hpp>
#include <view_ferry/menu.hpp>

namespace view_ferry {
    class MenuBindingTarget;
}  // namespace view_ferry

// Each row describes one command. Menu validates the complete replacement.
class view_ferry::MenuBindingTarget final
    : public view_ferry::ItemBindingTarget {
public:
    explicit MenuBindingTarget(Menu& menu) noexcept : menu_(menu) {}

    ErrorCode apply_items(const std::vector<ModelItem>& items,
                          ModelRevision) noexcept override {
        try {
            std::vector<MenuItem> commands(items.size());
            for (std::size_t i = 0; i < items.size(); ++i) {
                commands[i].id = items[i].key;
                commands[i].text = items[i].text;
                commands[i].enabled = items[i].enabled;
            }
            return menu_.set_items(commands);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

private:
    Menu& menu_;
};

#endif  // VIEW_FERRY_MENU_BINDING_HPP_
