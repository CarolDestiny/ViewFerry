// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <view_ferry/combo_box.hpp>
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

    bool in_loop(DWORD id, DWORD flags) {
        GUITHREADINFO info = {};
        info.cbSize = sizeof(info);
        VF_CHECK(GetGUIThreadInfo(id, &info));
        return (info.flags & flags) != 0;
    }

    void wait_for_loop(DWORD id, DWORD flags, bool expected) {
        const auto start = GetTickCount();
        while (in_loop(id, flags) != expected) {
            VF_CHECK(GetTickCount() - start < 2500);
            Sleep(5);
        }
    }

    void check_requests(MainWindows& window, DWORD id, DWORD flags) {
        // The test thread is a worker. No one cancels the native loop until
        // both the write and the read have returned through its message pump.
        std::string title;
        VF_CHECK(window.set_title("In a native loop") == OK);
        VF_CHECK(window.title(title) == OK && title == "In a native loop");
        ObservationSnapshot snapshot;
        VF_CHECK(window.observation_snapshot(snapshot) == OK);
        VF_CHECK(snapshot.controls.size() == 1);
        VF_CHECK(in_loop(id, flags));
    }
}  // namespace

int main(int argc, char** argv) {
    VF_CHECK(argc == 2);
    const std::string mode(argv[1]);
    ComboBox combo;
    std::unique_ptr<MainWindows> owner(new MainWindows);
    auto& window = *owner;
    const auto title = std::string("ViewFerry modal test ") +
                       std::to_string(GetCurrentProcessId());
    VF_CHECK(window.construct() == OK && window.set_title(title) == OK);
    VF_CHECK(combo.set_items({"First", "Second"}) == OK);
    VF_CHECK(combo.set_size({180, 36}) == OK && window.attach(combo) == OK);
    VF_CHECK(window.show() == OK);
    const auto root = FindWindowA("ViewFerry.MainWindows", title.c_str());
    DWORD pid = 0;
    const auto id = GetWindowThreadProcessId(root, &pid);
    VF_CHECK(root && id && pid == GetCurrentProcessId());
    const auto child = GetWindow(root, GW_CHILD);
    VF_CHECK(child && combo.focus() == OK);

    if (mode == "menu" || mode == "raii") {
        const auto open_menu = [&] {
            VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_F4, 1));
            wait_for_loop(id, GUI_INMENUMODE, true);
        };
        open_menu();
        if (mode == "raii") {
            owner.reset();
            bool attached = true;
            VF_CHECK(!IsWindow(root) && !IsWindow(child));
            VF_CHECK(combo.is_attached(attached) == OK && !attached);
            return 0;
        }
        check_requests(window, id, GUI_INMENUMODE);
        VF_CHECK(PostMessageW(child, WM_CANCELMODE, 0, 0));
        wait_for_loop(id, GUI_INMENUMODE, false);

        // A control callback still owns the popup. Neither request may tear
        // down its stack, but it must return and let the popup unwind.
        open_menu();
        VF_CHECK(window.close() == ErrorCode::INVALID_STATE);
        wait_for_loop(id, GUI_INMENUMODE, false);
        VF_CHECK(window.state() == MainWindowsState::READY);
        open_menu();
        VF_CHECK(window.destruct() == ErrorCode::INVALID_STATE);
        wait_for_loop(id, GUI_INMENUMODE, false);
        VF_CHECK(window.state() == MainWindowsState::READY);
    } else {
        VF_CHECK(mode == "move" || mode == "size");
        const WPARAM action = mode == "move" ? SC_MOVE : SC_SIZE | WMSZ_RIGHT;
        VF_CHECK(PostMessageW(root, WM_SYSCOMMAND, action, 0));
        wait_for_loop(id, GUI_INMOVESIZE, true);
        check_requests(window, id, GUI_INMOVESIZE);
        if (mode == "move") {
            VF_CHECK(window.destruct() == OK);
            VF_CHECK(!IsWindow(root));
            return 0;
        }
        VF_CHECK(PostMessageW(root, WM_CANCELMODE, 0, 0));
        wait_for_loop(id, GUI_INMOVESIZE, false);
    }
    VF_CHECK(window.close() == OK && window.wait_closed() == OK);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
