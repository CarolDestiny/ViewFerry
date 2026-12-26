// SPDX-License-Identifier: Apache-2.0

#include "../gallery_inputs.hpp"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <view_ferry/main_windows.hpp>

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

    void input(HWND window, Control& control, WPARAM key,
               bool character = false) {
        VF_CHECK(control.focus() == OK);
        GUITHREADINFO info = {};
        info.cbSize = sizeof(info);
        VF_CHECK(GetGUIThreadInfo(GetWindowThreadProcessId(window, nullptr),
                                  &info) &&
                 info.hwndFocus && IsChild(window, info.hwndFocus));
        bool focus = false;
        VF_CHECK(control.is_focused(focus) == OK && focus);
        if (character) {
            SendMessageW(info.hwndFocus, WM_CHAR, key, 1);
        } else {
            SendMessageW(info.hwndFocus, WM_KEYDOWN, key, 1);
            SendMessageW(info.hwndFocus, WM_KEYUP, key, 0xc0000001u);
        }
    }
}  // namespace

int main() {
    using namespace demo;
    Label summary_label, hint, caption, first, second, content;
    TransferSummary summary(summary_label);
    FileName name(summary);
    Mirror mirror(summary);
    AllowCustomMirror custom(mirror, hint);
    TransferSpeed speed(caption);
    SpeedFormat percent(speed, true), fraction(speed, false);
    LimitSpeed limit(speed);
    ScrollView preview;
    GalleryTabs tabs(preview);
    MainWindows window;

    const auto title =
        "ViewFerry Gallery Input " + std::to_string(GetCurrentProcessId());
    VF_CHECK(window.construct() == OK && window.set_title(title) == OK &&
             window.set_size(640, 420) == OK);
    const auto attach = [&](Control& c, int x, int y, int height) {
        VF_CHECK(c.set_position({x, y}) == OK &&
                 c.set_size({280, height}) == OK && window.attach(c) == OK);
    };

    VF_CHECK(summary.file("file") == OK && summary.mirror("Primary") == OK &&
             name.set_text("file") == OK && name.set_selection(4, 4) == OK);
    VF_CHECK(mirror.set_items({"Primary", "Backup"}) == OK &&
             mirror.set_current_index(0) == OK &&
             mirror.set_editable(true) == OK);
    VF_CHECK(custom.set_checked(true) == OK && limit.set_checked(true) == OK);
    VF_CHECK(percent.set_group("format") == OK &&
             fraction.set_group("format") == OK &&
             percent.set_checked(true) == OK &&
             speed.set_range(10, 100) == OK && speed.set_value(64) == OK &&
             speed.update() == OK);
    VF_CHECK(content.set_size({260, 300}) == OK &&
             preview.set_content_size({260, 300}) == OK &&
             preview.set_content(content) == OK &&
             tabs.add_page(first, "Preview") == OK &&
             tabs.add_page(second, "Details") == OK);
    attach(name, 10, 10, 36);
    attach(mirror, 10, 60, 36);
    attach(custom, 10, 110, 36);
    attach(speed, 320, 10, 36);
    attach(percent, 320, 60, 36);
    attach(fraction, 320, 110, 36);
    attach(limit, 320, 160, 36);
    attach(preview, 10, 220, 100);
    attach(tabs, 320, 220, 100);
    VF_CHECK(window.show() == OK);
    const auto native = FindWindowA("ViewFerry.MainWindows", title.c_str());
    DWORD pid = 0;
    VF_CHECK(native && GetWindowThreadProcessId(native, &pid) &&
             pid == GetCurrentProcessId());
    std::string value;
    input(native, name, 'X', true);
    VF_CHECK(summary_label.text(value) == OK && value == "fileX   /   Primary");
    input(native, mirror, VK_DOWN);
    VF_CHECK(summary_label.text(value) == OK && value == "fileX   /   Backup");
    input(native, mirror, 'Y', true);
    VF_CHECK(summary_label.text(value) == OK && value == "fileX   /   BackupY");
    input(native, custom, VK_SPACE);
    bool flag = true;
    VF_CHECK(mirror.is_editable(flag) == OK && !flag);
    input(native, speed, VK_RIGHT);
    VF_CHECK(speed.rate() == 65 && caption.text(value) == OK &&
             value == "Speed limit   65%");
    input(native, fraction, VK_SPACE);
    VF_CHECK(caption.text(value) == OK && value == "Speed limit   65 / 100");
    input(native, limit, VK_SPACE);
    VF_CHECK(speed.rate() == 100 && speed.is_enabled(flag) == OK && !flag);
    input(native, limit, VK_SPACE);
    VF_CHECK(speed.rate() == 65 && speed.is_enabled(flag) == OK && flag);
    input(native, tabs, VK_END);
    ControlPosition offset = {};
    VF_CHECK(preview.scroll_offset(offset) == OK && offset.y > 0);
    input(native, tabs, VK_HOME);
    VF_CHECK(preview.scroll_offset(offset) == OK && offset.y == 0);
    VF_CHECK(window.close() == OK && window.destruct() == OK);
    return 0;
}
