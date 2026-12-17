// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/control.hpp>

using namespace view_ferry;
struct TestControl final : Control {};

#define VF_CHECK(condition)  \
    do {                     \
        if (!(condition)) {  \
            return __LINE__; \
        }                    \
    } while (false)

int main() {
    TestControl control;
    const Control& query = control;
    bool flag = true;
    ControlPosition position = {};
    ControlSize size = {};
    constexpr auto OK = ErrorCode::SUCCESS;
    VF_CHECK(query.is_attached(flag) == OK && !flag);
    VF_CHECK(control.focus() == ErrorCode::INVALID_STATE);
    VF_CHECK(query.is_focused(flag) == OK && !flag);
    VF_CHECK(control.invalidate() == ErrorCode::INVALID_STATE);
    VF_CHECK(query.position(position) == OK && !position.x && !position.y);
    VF_CHECK(query.size(size) == OK && size.width == 1 && size.height == 1);
    VF_CHECK(query.is_enabled(flag) == OK && flag);
    VF_CHECK(query.is_visible(flag) == OK && flag);
    VF_CHECK(control.set_position({-12, 20}) == OK);
    VF_CHECK(query.position(position) == OK && position.x == -12 &&
             position.y == 20);
    VF_CHECK(control.set_size({80, 32}) == OK);
    VF_CHECK(control.set_size({-1, 9}) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(control.set_size({1, 0}) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(query.size(size) == OK && size.width == 80 && size.height == 32);
    VF_CHECK(control.hide() == OK && query.is_visible(flag) == OK && !flag);
    VF_CHECK(control.disable() == OK && query.is_enabled(flag) == OK && !flag);
    VF_CHECK(control.show() == OK && query.is_visible(flag) == OK && flag);
    VF_CHECK(control.enable() == OK && query.is_enabled(flag) == OK && flag);
    return 0;
}
