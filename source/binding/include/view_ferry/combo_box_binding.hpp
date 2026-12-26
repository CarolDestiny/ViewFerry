// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_COMBO_BOX_BINDING_HPP_
#define VIEW_FERRY_COMBO_BOX_BINDING_HPP_

#include <view_ferry/combo_box.hpp>
#include <view_ferry/item_binding.hpp>

namespace view_ferry {
    class ComboBoxBindingTarget;
}  // namespace view_ferry

class view_ferry::ComboBoxBindingTarget final
    : public view_ferry::ItemBindingTarget {
public:
    explicit ComboBoxBindingTarget(ComboBox& control) noexcept
        : control_(control) {}

    ErrorCode apply_items(const std::vector<ModelItem>& items,
                          ModelRevision) noexcept override {
        return control_.set_options(items);
    }

private:
    ComboBox& control_;
};

#endif  // VIEW_FERRY_COMBO_BOX_BINDING_HPP_
