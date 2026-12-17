// SPDX-License-Identifier: Apache-2.0

#include <type_traits>
#include <view_ferry/control.hpp>

using namespace view_ferry;
struct TestControl : Control {
    ErrorCode on_create() noexcept override { return ErrorCode::SUCCESS; }
    void on_destroy() noexcept override {}
    void on_draw(const ControlDrawEvent&) noexcept override {}
    void on_mouse_down(const MouseEvent&) noexcept override {}
    void on_mouse_up(const MouseEvent&) noexcept override {}
    void on_mouse_move(const MouseEvent&) noexcept override {}
    void on_key_down(const KeyEvent&) noexcept override {}
    void on_key_up(const KeyEvent&) noexcept override {}
};

static_assert(!std::is_copy_constructible<TestControl>::value, "no copy");
static_assert(!std::is_move_constructible<TestControl>::value, "no move");
static_assert(!std::is_copy_assignable<TestControl>::value, "no assignment");
static_assert(!std::is_move_assignable<TestControl>::value,
              "no move assignment");
static_assert(std::has_virtual_destructor<Control>::value,
              "virtual destructor");
static_assert(std::is_nothrow_default_constructible<TestControl>::value,
              "no exceptions");
