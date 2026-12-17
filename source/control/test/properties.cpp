// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/control.hpp>

using namespace view_ferry;
struct TestControl final : Control {};

#define VF_CHECK(condition)                \
    do {                                   \
        if (!(condition)) return __LINE__; \
    } while (false)

int main() {
    TestControl control;
    const Control& query = control;
    bool flag = true;
    ControlPosition position = {};
    ControlSize size = {};
    const auto ok = ErrorCode::SUCCESS;
    VF_CHECK(query.is_attached(flag) == ok && !flag);
    VF_CHECK(query.position(position) == ok && !position.x && !position.y);
    VF_CHECK(query.size(size) == ok && size.width == 1 && size.height == 1);
    VF_CHECK(query.is_enabled(flag) == ok && flag);
    VF_CHECK(query.is_visible(flag) == ok && flag);
    VF_CHECK(control.set_position({-12, 20}) == ok);
    VF_CHECK(query.position(position) == ok && position.x == -12 &&
             position.y == 20);
    VF_CHECK(control.set_size({80, 32}) == ok);
    VF_CHECK(control.set_size({-1, 9}) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(control.set_size({1, 0}) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(query.size(size) == ok && size.width == 80 && size.height == 32);
    VF_CHECK(control.hide() == ok && query.is_visible(flag) == ok && !flag);
    VF_CHECK(control.disable() == ok && query.is_enabled(flag) == ok && !flag);
    VF_CHECK(control.show() == ok && query.is_visible(flag) == ok && flag);
    VF_CHECK(control.enable() == ok && query.is_enabled(flag) == ok && flag);
    return 0;
}
