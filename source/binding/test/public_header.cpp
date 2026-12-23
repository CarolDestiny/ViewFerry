// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/binding.hpp>

struct Target final : view_ferry::ValueBindingTarget {
    view_ferry::ErrorCode apply_value(const view_ferry::ModelValue&,
                                      view_ferry::ModelRevision) noexcept override {
        return view_ferry::ErrorCode::SUCCESS;
    }
};

int main() {
    view_ferry::ValueBinding binding;
    return binding.active() ? 1 : 0;
}
