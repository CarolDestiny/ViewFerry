// SPDX-License-Identifier: Apache-2.0

#include <type_traits>
#include <view_ferry/error.hpp>

using view_ferry::ErrorCode;

static_assert(
    std::is_same<std::underlying_type<ErrorCode>::type, std::uint32_t>::value,
    "Error codes must use unsigned 32-bit values");
static_assert(static_cast<std::uint32_t>(ErrorCode::SUCCESS) == 0,
              "Success must be zero");
static_assert(static_cast<std::uint32_t>(ErrorCode::INVALID_ARGUMENT) ==
                  0x00000001,
              "Common error codes must remain stable");
static_assert(static_cast<std::uint32_t>(ErrorCode::THREAD_JOIN_FAILED) ==
                  0x00010002,
              "Thread error codes must remain stable");
static_assert(static_cast<std::uint32_t>(ErrorCode::WINDOW_CLOSING) ==
                  0x00020003,
              "Window error codes must remain stable");
