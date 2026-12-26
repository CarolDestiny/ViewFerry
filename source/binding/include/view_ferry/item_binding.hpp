// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_ITEM_BINDING_HPP_
#define VIEW_FERRY_ITEM_BINDING_HPP_

#include <view_ferry/item_model.hpp>

namespace view_ferry {
    class ItemBindingTarget;
    class ItemBinding;
}  // namespace view_ferry

class view_ferry::ItemBindingTarget {
public:
    virtual ~ItemBindingTarget() noexcept {}

    virtual ErrorCode apply_items(const std::vector<ModelItem>& items,
                                  ModelRevision revision) noexcept = 0;
};

class view_ferry::ItemBinding {
public:
    ItemBinding() noexcept;
    ~ItemBinding() noexcept;

    ItemBinding(const ItemBinding&) = delete;
    ItemBinding& operator=(const ItemBinding&) = delete;
    ItemBinding(ItemBinding&&) = delete;
    ItemBinding& operator=(ItemBinding&&) = delete;

    ErrorCode bind(ItemModel& model, ItemBindingTarget& target) noexcept;
    // Stop accepting updates without waiting for an in-flight delivery.
    // Call unbind() before releasing the model or target, or binding again.
    ErrorCode request_unbind() noexcept;
    ErrorCode unbind() noexcept;
    bool active() const noexcept;
    ErrorCode last_error() const noexcept;
    ModelRevision applied_revision() const noexcept;

private:
    struct Impl;
    Impl* impl_;
};

#endif  // VIEW_FERRY_ITEM_BINDING_HPP_
