// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <view_ferry/check_box.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/toggle_switch.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto INSIDE = MAKELPARAM(8, 8);

    bool checked_property(const ObservationSnapshot& snapshot, const char* type,
                          bool checked) noexcept {
        for (const auto& control : snapshot.controls) {
            if (control.type == type) {
                for (const auto& property : control.properties) {
                    if (property.name == "checked") {
                        return property.value == (checked ? "true" : "false");
                    }
                }
            }
        }
        return false;
    }

    bool send(HWND hwnd, UINT message, WPARAM key, LPARAM flags) noexcept {
        DWORD_PTR result = 0;
        return hwnd && SendMessageTimeoutW(hwnd, message, key, flags,
                                           SMTO_ABORTIFHUNG, 3000, &result);
    }

    template <typename Toggle>
    struct Probe final : Toggle {
        MainWindows* window = nullptr;
        HWND native = nullptr;
        unsigned int toggles = 0;
        bool valid = true;
        bool last = false;
        bool restore = false;

        void on_focus_gained() noexcept override { native = GetFocus(); }

        void on_toggled(bool checked) noexcept override {
            ++toggles;
            last = checked;
            bool current = false;
            ObservationSnapshot snapshot;
            valid =
                valid && native &&
                GetWindowThreadProcessId(native, nullptr) ==
                    GetCurrentThreadId() &&
                this->is_checked(current) == OK && current == checked &&
                window->observation_snapshot(snapshot) == OK &&
                checked_property(snapshot, this->observation_type(), checked);
            if (restore) {
                restore = false;
                valid = valid && this->set_checked(!checked) == OK &&
                        this->is_checked(current) == OK && current != checked;
            }
        }
    };

    template <typename Toggle>
    bool exercise() {
        Probe<Toggle> toggle;
        MainWindows window;
        toggle.window = &window;
        bool checked = false;
        ObservationSnapshot initial, current;

        VF_CHECK(toggle.set_checked(true) == OK &&
                 toggle.set_size({120, 32}) == OK);
        VF_CHECK(window.construct() == OK && window.attach(toggle) == OK);
        VF_CHECK(window.show() == OK && toggle.focus() == OK && toggle.native);
        VF_CHECK(window.observation_snapshot(initial) == OK);
        VF_CHECK(checked_property(initial, toggle.observation_type(), true));

        VF_CHECK(toggle.set_checked(true) == OK);
        VF_CHECK(window.observation_snapshot(current) == OK &&
                 current.revision == initial.revision && toggle.toggles == 0);
        VF_CHECK(toggle.set_checked(false) == OK);
        VF_CHECK(window.observation_snapshot(current) == OK &&
                 current.revision == initial.revision + 1 &&
                 toggle.toggles == 0);

        VF_CHECK(send(toggle.native, WM_LBUTTONDOWN, MK_LBUTTON, INSIDE) &&
                 send(toggle.native, WM_LBUTTONUP, 0, INSIDE));
        VF_CHECK(toggle.valid && toggle.toggles == 1 && toggle.last);
        VF_CHECK(window.observation_snapshot(current) == OK &&
                 current.revision == initial.revision + 2);

        toggle.restore = true;
        VF_CHECK(send(toggle.native, WM_KEYDOWN, VK_SPACE, 1) &&
                 send(toggle.native, WM_KEYDOWN, VK_SPACE, 1L << 30) &&
                 send(toggle.native, WM_KEYUP, VK_SPACE, 0));
        VF_CHECK(toggle.valid && toggle.toggles == 2 && !toggle.last &&
                 toggle.is_checked(checked) == OK && checked);
        VF_CHECK(window.observation_snapshot(current) == OK &&
                 current.revision == initial.revision + 4);

        VF_CHECK(toggle.disable() == OK &&
                 window.observation_snapshot(initial) == OK);
        VF_CHECK(send(toggle.native, WM_LBUTTONDOWN, MK_LBUTTON, INSIDE) &&
                 send(toggle.native, WM_LBUTTONUP, 0, INSIDE) &&
                 send(toggle.native, WM_KEYDOWN, VK_RETURN, 1) &&
                 send(toggle.native, WM_KEYUP, VK_RETURN, 0));
        VF_CHECK(window.observation_snapshot(current) == OK &&
                 current.revision == initial.revision && toggle.toggles == 2);
        VF_CHECK(toggle.enable() == OK && toggle.focus() == OK);
        VF_CHECK(send(toggle.native, WM_LBUTTONDOWN, MK_LBUTTON, INSIDE) &&
                 send(toggle.native, WM_LBUTTONUP, 0, MAKELPARAM(130, 40)));
        VF_CHECK(toggle.toggles == 2 && toggle.is_checked(checked) == OK &&
                 checked);

        VF_CHECK(send(toggle.native, WM_KEYDOWN, VK_RETURN, 1) &&
                 send(toggle.native, WM_KEYUP, VK_RETURN, 0));
        VF_CHECK(toggle.valid && toggle.toggles == 3 && !toggle.last);
        VF_CHECK(window.destruct() == OK);
        return true;
    }
}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "toggle_switch") == 0) {
        return exercise<ToggleSwitch>() ? 0 : 1;
    }
    return exercise<CheckBox>() ? 0 : 1;
}
