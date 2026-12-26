// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/radio_button.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    bool checked_property(const ObservationSnapshot& snapshot,
                          const char* label, bool checked) noexcept {
        for (const auto& control : snapshot.controls) {
            if (control.type != "radio_button") {
                continue;
            }
            bool matched_label = false;
            bool matched_value = false;
            for (const auto& property : control.properties) {
                if (property.name == "text") {
                    matched_label = property.value == label;
                } else if (property.name == "checked") {
                    matched_value =
                        property.value == (checked ? "true" : "false");
                }
            }
            if (matched_label && matched_value) {
                return true;
            }
        }
        return false;
    }

    bool send(HWND hwnd, UINT message, WPARAM key, LPARAM flags) noexcept {
        DWORD_PTR result = 0;
        return hwnd && SendMessageTimeoutW(hwnd, message, key, flags,
                                           SMTO_ABORTIFHUNG, 3000, &result);
    }

    bool click(HWND hwnd) noexcept {
        return send(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 8)) &&
               send(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(8, 8));
    }

    struct Probe final : RadioButton {
        MainWindows* window = nullptr;
        Probe* sibling = nullptr;
        const char* label = nullptr;
        HWND native = nullptr;
        unsigned int selections = 0;
        bool valid = true;
        bool restore_sibling = false;

        void on_focus_gained() noexcept override { native = GetFocus(); }

        void on_selected() noexcept override {
            ++selections;
            ObservationSnapshot current;
            bool own_checked = false;
            bool sibling_checked = true;
            valid = valid && native &&
                    GetWindowThreadProcessId(native, nullptr) ==
                        GetCurrentThreadId() &&
                    is_checked(own_checked) == OK && own_checked &&
                    sibling->is_checked(sibling_checked) == OK &&
                    !sibling_checked &&
                    window->observation_snapshot(current) == OK &&
                    checked_property(current, label, true) &&
                    checked_property(current, sibling->label, false);
            if (restore_sibling) {
                restore_sibling = false;
                valid = valid && sibling->set_checked(true) == OK &&
                        is_checked(own_checked) == OK && !own_checked;
            }
        }
    };
}  // namespace

int main() {
    Probe alpha, beta;
    MainWindows window;
    alpha.window = beta.window = &window;
    alpha.sibling = &beta;
    beta.sibling = &alpha;
    alpha.label = "Network";
    beta.label = "Offline";
    VF_CHECK(alpha.set_text(alpha.label) == OK &&
             beta.set_text(beta.label) == OK);
    VF_CHECK(alpha.set_group("connection") == OK &&
             beta.set_group("connection") == OK &&
             beta.set_checked(true) == OK);
    VF_CHECK(alpha.set_size({128, 32}) == OK &&
             beta.set_size({128, 32}) == OK &&
             beta.set_position({0, 40}) == OK);
    VF_CHECK(window.construct() == OK && window.attach(alpha) == OK &&
             window.attach(beta) == OK && window.show() == OK);
    VF_CHECK(beta.focus() == OK && alpha.focus() == OK && alpha.native &&
             beta.native);
    VF_CHECK(alpha.selections == 0 && beta.selections == 0);

    ObservationSnapshot before, after;
    VF_CHECK(window.observation_snapshot(before) == OK);
    VF_CHECK(beta.set_checked(true) == OK &&
             beta.set_group("connection") == OK);
    VF_CHECK(window.observation_snapshot(after) == OK &&
             after.revision == before.revision);
    VF_CHECK(send(alpha.native, WM_KEYDOWN, VK_SPACE, 1) &&
             send(alpha.native, WM_KEYUP, VK_SPACE, 0));
    VF_CHECK(alpha.valid && alpha.selections == 1 && beta.selections == 0);
    VF_CHECK(window.observation_snapshot(after) == OK &&
             after.revision == before.revision + 2);

    const auto selected_revision = after.revision;
    VF_CHECK(click(alpha.native) && window.observation_snapshot(after) == OK);
    VF_CHECK(after.revision == selected_revision && alpha.selections == 1);

    VF_CHECK(beta.disable() == OK && window.observation_snapshot(before) == OK);
    VF_CHECK(send(alpha.native, WM_KEYDOWN, VK_RIGHT, 1) && click(beta.native));
    VF_CHECK(window.observation_snapshot(after) == OK &&
             after.revision == before.revision && beta.selections == 0);

    VF_CHECK(beta.enable() == OK &&
             send(alpha.native, WM_KEYDOWN, VK_RIGHT, 1));
    VF_CHECK(beta.valid && beta.selections == 1 && alpha.selections == 1);
    VF_CHECK(window.observation_snapshot(before) == OK);
    alpha.restore_sibling = true;
    VF_CHECK(click(alpha.native));
    VF_CHECK(alpha.valid && alpha.selections == 2 && beta.selections == 1);
    VF_CHECK(window.observation_snapshot(after) == OK &&
             after.revision == before.revision + 4 &&
             checked_property(after, alpha.label, false) &&
             checked_property(after, beta.label, true));

    VF_CHECK(window.destruct() == OK);
    return 0;
}
