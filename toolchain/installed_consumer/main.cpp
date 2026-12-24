// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

#ifdef _MSVC_LANG
#define VF_CONSUMER_STD _MSVC_LANG
#else
#define VF_CONSUMER_STD __cplusplus
#endif

// An exported dependency must preserve the caller's selected language mode.
#if VF_CONSUMER_CXX_LEVEL == 11
static_assert(VF_CONSUMER_STD == 201103L, "Expected C++11");
#elif VF_CONSUMER_CXX_LEVEL == 14
static_assert(VF_CONSUMER_STD == 201402L, "Expected C++14");
#elif VF_CONSUMER_CXX_LEVEL == 17
static_assert(VF_CONSUMER_STD == 201703L, "Expected C++17");
#else
#error Unexpected language mode
#endif

int main() {
    using view_ferry::Button;
    using view_ferry::ErrorCode;
    using view_ferry::MainWindows;
    using view_ferry::MainWindowsState;

    Button button;
    MainWindows window;
    constexpr auto OK = ErrorCode::SUCCESS;
    if (window.state() != MainWindowsState::EMPTY) {
        std::fputs("A new window should be empty\n", stderr);
        return 1;
    }

#ifdef _WIN32
    bool visible = true;
    if (window.construct() != OK || window.is_visible(visible) != OK ||
        visible || window.attach(button) != OK) {
        std::fputs("Could not attach the button to a hidden window\n", stderr);
        return 1;
    }
#endif

    std::string text;
    if (button.set_text("Installed ViewFerry") != OK ||
        button.text(text) != OK || text != "Installed ViewFerry") {
        std::fputs("Could not round-trip button text\n", stderr);
        return 1;
    }

    if (window.destruct() != OK || window.state() != MainWindowsState::EMPTY) {
        std::fputs("Could not clean up the window\n", stderr);
        return 1;
    }
    return 0;
}
