// SPDX-License-Identifier: Apache-2.0

#include <windows.h>
#include <imm.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/text_edit.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct Probe final : view_ferry::TextEdit {
        HWND child = nullptr;
        unsigned focus_lost = 0;
        std::atomic<bool> draw_ok{true};

    protected:
        void on_focus_gained() noexcept override { child = GetFocus(); }
        void on_focus_lost() noexcept override { ++focus_lost; }
        void on_draw_error(view_ferry::ErrorCode) noexcept override {
            draw_ok = false;
        }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    Probe edit;
    TextEdit other;
    MainWindows window;
    const std::string initial = "before attach";
    const std::string updated = "worker update \xe4\xb8\x96\xe7\x95\x8c";
    VF_CHECK(edit.set_text(initial) == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_size({240, 40}) == ErrorCode::SUCCESS);
    VF_CHECK(other.set_position({0, 50}) == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(edit) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(other) == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(edit.focus() == ErrorCode::SUCCESS && edit.child != nullptr);
    Sleep(30);

    std::atomic<bool> worker_ok{false};
    std::thread worker([&edit, &updated, &worker_ok] {
        worker_ok = edit.set_text(updated) == ErrorCode::SUCCESS;
    });
    worker.join();
    VF_CHECK(worker_ok.load());
    Sleep(30);

    std::string result;
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS);
    VF_CHECK(result == updated);
    SendMessageW(edit.child, WM_CHAR, L'!', 0);
    SendMessageW(edit.child, WM_CHAR, L'界', 0);
    SendMessageW(edit.child, WM_CHAR, 0xd83c, 0);
    SendMessageW(edit.child, WM_CHAR, 0xdf0d, 0);
    const std::string with_input = updated + "!\xe7\x95\x8c\xf0\x9f\x8c\x8d";
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == with_input);
    SendMessageW(edit.child, WM_KEYDOWN, VK_BACK, 0);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS &&
             result == updated + "!\xe7\x95\x8c");
    VF_CHECK(edit.set_selection(0, 1) == ErrorCode::SUCCESS);
    Sleep(30);
    VF_CHECK(edit.draw_ok.load());
    std::size_t selection_start = 99;
    std::size_t selection_end = 99;
    VF_CHECK(edit.selection(selection_start, selection_end) ==
                 ErrorCode::SUCCESS &&
             selection_start == 0 && selection_end == 1);
    VF_CHECK(edit.set_selection(999, 999) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(edit.selection(selection_start, selection_end) ==
                 ErrorCode::SUCCESS &&
             selection_start == 0 && selection_end == 1);
    VF_CHECK(OpenClipboard(nullptr) != FALSE);
    VF_CHECK(edit.copy_selection() == ErrorCode::WINDOW_OPERATION_FAILED);
    VF_CHECK(edit.cut_selection() == ErrorCode::WINDOW_OPERATION_FAILED);
    VF_CHECK(edit.paste() == ErrorCode::WINDOW_OPERATION_FAILED);
    CloseClipboard();
    SendMessageW(edit.child, WM_CHAR, L'X', 0);
    const std::string replaced = "X" + updated.substr(1) + "!\xe7\x95\x8c";
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == replaced);
    VF_CHECK(edit.set_selection(0, 1) == ErrorCode::SUCCESS);
    SendMessageW(edit.child, WM_KEYDOWN, VK_BACK, 0);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS &&
             result == updated.substr(1) + "!\xe7\x95\x8c");
    VF_CHECK(edit.set_text("abc") == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_selection(1, 1) == ErrorCode::SUCCESS);
    SendMessageW(edit.child, WM_KEYDOWN, VK_DELETE, 0);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == "ac");
    VF_CHECK(edit.set_selection(1, 2) == ErrorCode::SUCCESS);
    SendMessageW(edit.child, WM_KEYDOWN, VK_DELETE, 0);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == "a");
    const std::string restored = updated.substr(1) + "!\xe7\x95\x8c";
    VF_CHECK(edit.set_text(restored) == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_text("abc") == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_selection(1, 1) == ErrorCode::SUCCESS);
    SendMessageW(edit.child, WM_KEYDOWN, VK_LEFT, 0);
    VF_CHECK(edit.selection(selection_start, selection_end) ==
                 ErrorCode::SUCCESS &&
             selection_start == 0 && selection_end == 0);
    VF_CHECK(edit.set_selection(1, 1) == ErrorCode::SUCCESS);
    SendMessageW(edit.child, WM_KEYDOWN, VK_SHIFT, 0);
    SendMessageW(edit.child, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(edit.child, WM_KEYUP, VK_SHIFT, 0);
    VF_CHECK(edit.selection(selection_start, selection_end) ==
                 ErrorCode::SUCCESS && selection_start == 1 &&
             selection_end == 2);
    SendMessageW(edit.child, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(edit.child, WM_KEYDOWN, VK_RIGHT, 0);
    VF_CHECK(edit.selection(selection_start, selection_end) ==
                 ErrorCode::SUCCESS &&
             selection_start == 3 && selection_end == 3);
    VF_CHECK(edit.set_selection(0, 2) == ErrorCode::SUCCESS);
    SendMessageW(edit.child, WM_KEYDOWN, VK_LEFT, 0);
    VF_CHECK(edit.selection(selection_start, selection_end) ==
                 ErrorCode::SUCCESS &&
             selection_start == 0 && selection_end == 0);
    VF_CHECK(edit.set_text(restored) == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_text("abcd") == ErrorCode::SUCCESS);
    SendMessageW(edit.child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(10, 20));
    SendMessageW(edit.child, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(220, 20));
    SendMessageW(edit.child, WM_LBUTTONUP, 0, MAKELPARAM(220, 20));
    VF_CHECK(edit.selection(selection_start, selection_end) ==
                 ErrorCode::SUCCESS &&
             selection_start == 0 && selection_end == 4);
    const std::string long_text = "abcdefghijklmnopqrstuvwxyz0123456789";
    VF_CHECK(edit.set_size({120, 40}) == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_text(long_text) == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_selection(long_text.size(), long_text.size()) ==
             ErrorCode::SUCCESS);
    Sleep(30);
    SendMessageW(edit.child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(110, 20));
    SendMessageW(edit.child, WM_LBUTTONUP, 0, MAKELPARAM(110, 20));
    VF_CHECK(edit.selection(selection_start, selection_end) ==
                 ErrorCode::SUCCESS &&
             selection_start == long_text.size() &&
             selection_end == long_text.size());
    SendMessageW(edit.child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(110, 20));
    SendMessageW(edit.child, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(-300, 20));
    SendMessageW(edit.child, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(0, 20));
    SendMessageW(edit.child, WM_LBUTTONUP, 0, MAKELPARAM(0, 20));
    VF_CHECK(edit.selection(selection_start, selection_end) ==
                 ErrorCode::SUCCESS &&
             selection_start == 0 && selection_end == long_text.size());
    VF_CHECK(edit.set_text("abc") == ErrorCode::SUCCESS);
    VF_CHECK(edit.set_selection(1, 1) == ErrorCode::SUCCESS);
    SendMessageW(edit.child, WM_CHAR, L'X', 0);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == "aXbc");
    VF_CHECK(edit.undo() == ErrorCode::SUCCESS);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == "abc");
    VF_CHECK(edit.redo() == ErrorCode::SUCCESS);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == "aXbc");
    VF_CHECK(edit.undo() == ErrorCode::SUCCESS);
    SendMessageW(edit.child, WM_KEYDOWN, VK_CONTROL, 0);
    SendMessageW(edit.child, WM_KEYDOWN, 'Y', 0);
    SendMessageW(edit.child, WM_KEYUP, VK_CONTROL, 0);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == "aXbc");
    VF_CHECK(edit.set_text(restored) == ErrorCode::SUCCESS);
    const HIMC composition_context = ImmCreateContext();
    VF_CHECK(composition_context != nullptr);
    const HIMC previous_context =
        ImmAssociateContext(edit.child, composition_context);
    SendMessageW(edit.child, WM_IME_COMPOSITION, 0, GCS_COMPSTR);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == restored);
    SendMessageW(edit.child, WM_IME_ENDCOMPOSITION, 0, 0);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == restored);
    SendMessageW(edit.child, WM_IME_COMPOSITION, 0, GCS_COMPSTR);
    VF_CHECK(other.focus() == ErrorCode::SUCCESS);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS && result == restored);
    ImmAssociateContext(edit.child, previous_context);
    ImmDestroyContext(composition_context);
    VF_CHECK(edit.focus_lost > 0);
    VF_CHECK(edit.focus() == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(edit) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(other) == ErrorCode::SUCCESS);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS);
    VF_CHECK(result == updated.substr(1) + "!\xe7\x95\x8c");
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}
