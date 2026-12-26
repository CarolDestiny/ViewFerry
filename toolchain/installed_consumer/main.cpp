// SPDX-License-Identifier: Apache-2.0

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/observation_interaction_wire.hpp>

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

#if defined(_WIN32) || defined(VF_CONSUMER_HAS_X11)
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

    std::vector<std::uint8_t> query;
    view_ferry::InteractionRequest request;
    if (view_ferry::interaction_encode_request({}, query) != OK ||
        view_ferry::interaction_decode_request(query.data(), query.size(),
                                               request) != OK ||
        request.kind != view_ferry::InteractionKind::QUERY) {
        std::fputs("Could not round-trip a query\n", stderr);
        return 1;
    }
#if defined(_WIN32) || defined(VF_CONSUMER_HAS_X11)
    view_ferry::ObservationSnapshot snapshot;
    view_ferry::ObservationPage page;
    if (window.observation_snapshot(snapshot) != OK ||
        window.observation_page({snapshot.window, 0}, 1, page) != OK ||
        page.changes.size() != 1 || page.next.revision != 1 ||
        page.through != snapshot.revision || !page.has_more() ||
        window.observation_page(page.next, 100, page, page.through) != OK ||
        page.has_more() || page.next.revision != snapshot.revision ||
        page.changes.empty() || page.changes.front().revision != 2) {
        std::fputs("Could not page through installed window history\n", stderr);
        return 1;
    }

    view_ferry::InteractionAccess viewer;
    viewer.client = 1;
    viewer.connection = view_ferry::ObservationSessionConnectionState::OPEN;
    viewer.policy.sharing_enabled = true;
    view_ferry::InteractionResult result;
    if (window.interact(viewer, request, result) != OK ||
        result.status != view_ferry::InteractionStatus::SNAPSHOT ||
        !result.find_unique("button", text) || !result.click_targets.empty()) {
        std::fputs("Could not inspect the button as a viewer\n", stderr);
        return 1;
    }
#endif

    if (window.destruct() != OK || window.state() != MainWindowsState::EMPTY) {
        std::fputs("Could not clean up the window\n", stderr);
        return 1;
    }
    return 0;
}
