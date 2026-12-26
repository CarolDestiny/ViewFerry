// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_BINDING_HPP_
#define VIEW_FERRY_BINDING_HPP_

#include <view_ferry/model.hpp>

namespace view_ferry {
    class ValueBindingTarget;
    class ValueBinding;
}  // namespace view_ferry

class view_ferry::ValueBindingTarget {
public:
    virtual ~ValueBindingTarget() noexcept {}

    virtual ErrorCode apply_value(const ModelValue& value,
                                  ModelRevision revision) noexcept = 0;
};

class view_ferry::ValueBinding {
public:
    ValueBinding() noexcept;
    ~ValueBinding() noexcept;

    ValueBinding(const ValueBinding&) = delete;
    ValueBinding& operator=(const ValueBinding&) = delete;
    ValueBinding(ValueBinding&&) = delete;
    ValueBinding& operator=(ValueBinding&&) = delete;

    ErrorCode bind(ValueModel& model, ValueBindingTarget& target) noexcept;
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

#endif  // VIEW_FERRY_BINDING_HPP_
