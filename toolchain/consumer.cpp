// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/control.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/model.hpp>
#include <view_ferry/progress_bar.hpp>

#include "probe.hpp"

#ifdef _MSVC_LANG
#define VF_PROBE_STD _MSVC_LANG
#else
#define VF_PROBE_STD __cplusplus
#endif

// Fail if a dependency silently upgrades the caller's language mode.
#if VF_PROBE_LEVEL == 11
static_assert(VF_PROBE_STD == 201103L, "Expected C++11");
#elif VF_PROBE_LEVEL == 14
static_assert(VF_PROBE_STD == 201402L, "Expected C++14");
#elif VF_PROBE_LEVEL == 17
static_assert(VF_PROBE_STD == 201703L, "Expected C++17");
#else
#error Unexpected language mode
#endif

int main() { return ProbeWindowsDependencies() ? 0 : 1; }
