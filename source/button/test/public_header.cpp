// SPDX-License-Identifier: Apache-2.0

#include <string>
#include <type_traits>
#include <utility>
#include <view_ferry/button.hpp>

using namespace view_ferry;

struct TestButton final : Button {
    void on_click(const ButtonClickEvent&) noexcept override {}
};

static_assert(std::is_base_of<Control, Button>::value, "child control");
static_assert(std::is_nothrow_default_constructible<TestButton>::value,
              "nothrow construction");
static_assert(!std::is_copy_constructible<Button>::value, "stable address");
static_assert(!std::is_move_constructible<Button>::value, "stable address");
static_assert(noexcept(std::declval<Button&>().set_text(
                  std::declval<const std::string&>())),
              "nothrow setter");
static_assert(
    noexcept(std::declval<const Button&>().text(std::declval<std::string&>())),
    "nothrow query");
