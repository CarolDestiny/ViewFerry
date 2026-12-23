// SPDX-License-Identifier: Apache-2.0

#include <type_traits>
#include <utility>
#include <view_ferry/progress_bar.hpp>

using namespace view_ferry;

static_assert(std::is_base_of<Control, ProgressBar>::value,
              "child control");
static_assert(std::is_nothrow_default_constructible<ProgressBar>::value,
              "nothrow construction");
static_assert(!std::is_copy_constructible<ProgressBar>::value,
              "stable address");
static_assert(!std::is_move_constructible<ProgressBar>::value,
              "stable address");
static_assert(noexcept(std::declval<ProgressBar&>().set_range(0, 1)),
              "nothrow range setter");
static_assert(noexcept(std::declval<const ProgressBar&>().range(
                  std::declval<unsigned int&>(),
                  std::declval<unsigned int&>())),
              "nothrow range query");
static_assert(noexcept(std::declval<ProgressBar&>().set_value(0)),
              "nothrow value setter");
static_assert(noexcept(std::declval<const ProgressBar&>().value(
                  std::declval<unsigned int&>())),
              "nothrow value query");
