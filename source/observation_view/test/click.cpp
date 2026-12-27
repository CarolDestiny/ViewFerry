// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <view_ferry/observation_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Handler final : ObservationClickHandler {
        void on_click(const ObservationClick& click) noexcept override {
            window = click.window;
            revision = click.revision;
            identity = click.identity;
            ++count;
        }
        std::atomic<unsigned> count{0};
        std::atomic<ObservationIdentity> window{0}, identity{0};
        std::atomic<ObservationRevision> revision{0};
    };

    bool enabled(ObservationView& viewer) {
        ObservationSnapshot actual;
        VF_CHECK(viewer.rendered_snapshot(actual) == OK);
        for (const auto& control : actual.controls) {
            if (control.type == "button") {
                for (const auto& field : control.properties) {
                    if (field.name == "enabled") {
                        return field.value == "true";
                    }
                }
            }
        }
        VF_CHECK(false);
        return false;
    }

#ifdef _WIN32
    BOOL CALLBACK find_own_view(HWND window, LPARAM result) {
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        if (process == GetCurrentProcessId() && IsWindowVisible(window)) {
            wchar_t title[100] = {};
            GetWindowTextW(window, title, 100);
            if (lstrcmpW(title, L"ViewFerry | Remote control") == 0) {
                *reinterpret_cast<HWND*>(result) = window;
                return FALSE;
            }
        }
        return TRUE;
    }

    void click() {
        HWND window = nullptr;
        EnumWindows(find_own_view, reinterpret_cast<LPARAM>(&window));
        VF_CHECK(window);
        const auto button = GetWindow(window, GW_CHILD);
        VF_CHECK(button);
        DWORD_PTR result = 0;
        for (auto message : {WM_LBUTTONDOWN, WM_LBUTTONUP}) {
            VF_CHECK(SendMessageTimeoutW(button, message, 0, MAKELPARAM(6, 6),
                                         SMTO_ABORTIFHUNG, 2000, &result));
        }
    }
#endif
}  // namespace

int main() {
    Handler receiver;
    ObservationView view;
    ObservationSnapshot snapshot;
    snapshot.window = 700;
    snapshot.revision = 18;
    ObservationControl button;
    button.type = "button";
    button.identity = 42;
    button.properties = {{"width", "120"},
                         {"height", "40"},
                         {"text", "Advance"},
                         {"enabled", "true"}};
    snapshot.controls.push_back(button);
    VF_CHECK(view.construct_interactive(receiver) == OK);
    VF_CHECK(view.apply(snapshot) == OK && !enabled(view));
    VF_CHECK(view.apply_interactive(snapshot, {0}) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(view.apply_interactive(snapshot, {3}) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(view.apply_interactive(snapshot, {42, 42}) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(view.apply_interactive(snapshot, {42}) == OK && enabled(view));
    VF_CHECK(view.show() == OK && receiver.count == 0);
#ifdef _WIN32
    click();
    VF_CHECK(receiver.count == 1 && receiver.window == 700 &&
             receiver.identity == 42 && receiver.revision == 18);
#endif
    const unsigned count = receiver.count;
    ++snapshot.revision;
    snapshot.controls[0].properties.back().value = "false";
    VF_CHECK(view.apply_interactive(snapshot, {42}) == OK && !enabled(view));
#ifdef _WIN32
    click();
#endif
    snapshot.controls[0].properties.back().value = "true";
    VF_CHECK(view.apply_interactive(snapshot, {}) == OK && !enabled(view));
    VF_CHECK(view.apply_interactive(snapshot, {42}) == OK && enabled(view));
    VF_CHECK(view.apply(snapshot) == OK && !enabled(view));
#ifdef _WIN32
    click();
#endif
    VF_CHECK(receiver.count == count);
    ++snapshot.window;
    ++snapshot.revision;
    VF_CHECK(view.apply_interactive(snapshot, {42}) == OK && enabled(view));
#ifdef _WIN32
    click();
    VF_CHECK(receiver.count == count + 1 && receiver.window == 701 &&
             receiver.identity == 42 && receiver.revision == snapshot.revision);
#endif

    ObservationControl parent;
    parent.type = "label";
    parent.identity = 8;
    parent.properties = {{"enabled", "false"}};
    snapshot.controls[0].parent = parent.identity;
    snapshot.controls.push_back(parent);
    VF_CHECK(view.apply_interactive(snapshot, {42}) == OK && !enabled(view));
    VF_CHECK(view.apply_interactive(snapshot, {8}) ==
             ErrorCode::INVALID_ARGUMENT);
    ObservationView passive;
    VF_CHECK(passive.construct() == OK);
    VF_CHECK(passive.apply_interactive(snapshot, {42}) ==
             ErrorCode::INVALID_STATE);
    VF_CHECK(passive.apply(snapshot) == OK && !enabled(passive));
    return 0;
}
