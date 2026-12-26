// SPDX-License-Identifier: Apache-2.0

#include <utility>
#include <view_ferry/context_menu.hpp>

static_assert(noexcept(view_ferry::ContextMenu::show(
                  std::declval<view_ferry::Control&>(), {0, 0},
                  std::declval<const std::vector<view_ferry::MenuItem>&>(),
                  std::declval<std::string&>())),
              "Opening a context menu must report errors with ErrorCode");
