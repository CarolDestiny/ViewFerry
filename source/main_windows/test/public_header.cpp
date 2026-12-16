// SPDX-License-Identifier: Apache-2.0

#include <type_traits>
#include <view_ferry/main_windows.hpp>

static_assert(std::is_class<view_ferry::MainWindows>::value,
              "The public header must declare the window class");
