// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/control.hpp>

struct TestControl : view_ferry::Control {
    ~TestControl() noexcept override = default;
};
