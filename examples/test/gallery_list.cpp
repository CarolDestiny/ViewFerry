// SPDX-License-Identifier: Apache-2.0

#include "../gallery_list.hpp"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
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
    constexpr auto STALE = ErrorCode::INVALID_STATE;

    HWND focused(HWND window, Control& control) {
        bool focus = false;
        GUITHREADINFO info = {};
        info.cbSize = sizeof(info);
        VF_CHECK(control.is_focused(focus) == OK && focus &&
                 GetGUIThreadInfo(GetWindowThreadProcessId(window, nullptr),
                                  &info) &&
                 info.hwndFocus && IsChild(window, info.hwndFocus));
        return info.hwndFocus;
    }

    void press(HWND target, WPARAM key) {
        SendMessageW(target, WM_KEYDOWN, key, 1);
        SendMessageW(target, WM_KEYUP, key, 0xc0000001u);
    }

    void type(HWND target, const wchar_t* value) {
        while (*value) SendMessageW(target, WM_CHAR, *value++, 1);
    }
}  // namespace

int main() {
    using namespace demo;
    Label status;
    MutableItemModel rows, commands;
    GalleryList list(commands);
    GalleryMenu menu(status, rows, list);
    MenuBindingTarget target(menu);
    ItemBinding binding;
    MainWindows window;
    const auto title =
        "ViewFerry Gallery List " + std::to_string(GetCurrentProcessId());
    VF_CHECK(window.construct() == OK && window.set_title(title) == OK &&
             window.set_size(620, 235) == OK && add_model_items(rows) &&
             menu.prepare() && list.prepare_commands(menu) &&
             binding.bind(commands, target) == OK &&
             list.set_model(&rows) == OK);
    const auto attach = [&](Control& c, int x, int y, int w, int h) {
        VF_CHECK(c.set_position({x, y}) == OK && c.set_size({w, h}) == OK &&
                 window.attach(c) == OK);
    };
    attach(menu, 10, 10, 100, 180);
    attach(list, 120, 10, 180, 180);
    attach(menu.field, 310, 10, 284, 36);
    attach(menu.save_button, 310, 56, 136, 36);
    attach(menu.cancel_button, 456, 56, 138, 36);
    attach(status, 310, 102, 284, 72);
    VF_CHECK(window.show() == OK);
    const auto root = FindWindowA("ViewFerry.MainWindows", title.c_str());
    DWORD pid = 0;
    VF_CHECK(root && GetWindowThreadProcessId(root, &pid) &&
             pid == GetCurrentProcessId());
    const auto rename = [&]() {
        VF_CHECK(
            menu.activate("rename") == OK && menu.activate("remove") == STALE &&
            menu.activate("add") == STALE && menu.activate("rename") == STALE);
        return focused(root, menu.field);
    };
    const auto click = [&](Button& button) {
        VF_CHECK(button.focus() == OK);
        press(focused(root, button), VK_SPACE);
    };
    const auto expect_draft = [&](const std::string& expected) {
        std::string draft;
        bool error = false;
        VF_CHECK(menu.field.text(draft) == OK && draft == expected &&
                 menu.field.has_error(error) == OK && error);
    };
    ListSelection selected;
    VF_CHECK(list.focus() == OK && menu.activate("rename") == STALE);
    const auto native_list = focused(root, list);
    press(native_list, VK_F2);
    VF_CHECK(focused(root, list) == native_list);
    press(native_list, VK_HOME);
    press(native_list, VK_DOWN);
    VF_CHECK(list.selection(selected) == OK && selected.item.key == "Build");
    VF_CHECK(menu.focus() == OK);
    const auto native_menu = focused(root, menu);
    press(native_menu, VK_HOME);
    press(native_menu, VK_DOWN);
    press(native_menu, VK_RETURN);
    const auto field = focused(root, menu.field);
    std::size_t first = 0, last = 0;
    VF_CHECK(menu.field.selection(first, last) == OK && first == 0 &&
             last == 5);
    type(field, L"\u7f16\u8bd1");
    press(field, VK_RETURN);
    VF_CHECK(focused(root, list) == native_list &&
             list.selection(selected) == OK &&
             selected.item.text == "\xe7\xbc\x96\xe8\xaf\x91" &&
             selected.item.key == "Build" && selected.revision == 5);
    // F2 only requests editing from the focused list on a fresh key press.
    SendMessageW(native_list, WM_KEYDOWN, VK_F2, 0x40000001);
    SendMessageW(native_list, WM_KEYUP, VK_F2, 0xc0000001u);
    for (auto modifier : {VK_SHIFT, VK_CONTROL}) {
        SendMessageW(native_list, WM_KEYDOWN, modifier, 1);
        press(native_list, VK_F2);
        SendMessageW(native_list, WM_KEYUP, modifier, 0xc0000001u);
        VF_CHECK(focused(root, list) == native_list);
    }
    VF_CHECK(menu.focus() == OK);
    press(native_list, VK_F2);
    VF_CHECK(focused(root, menu) == native_menu && list.focus() == OK);
    press(native_list, VK_F2);
    VF_CHECK(focused(root, menu.field) == field && menu.field.undo() == STALE &&
             menu.field.redo() == STALE &&
             menu.field.selection(first, last) == OK && first == 0 &&
             last == 2);
    press(field, VK_HOME);
    VF_CHECK(menu.field.selection(first, last) == OK && first == 0 &&
             last == 0);
    press(field, VK_END);
    VF_CHECK(menu.field.selection(first, last) == OK && first == 2 &&
             last == 2);
    SendMessageW(field, WM_KEYDOWN, VK_CONTROL, 1);
    press(field, 'A');
    SendMessageW(field, WM_KEYUP, VK_CONTROL, 0xc0000001u);
    VF_CHECK(menu.field.selection(first, last) == OK && first == 0 &&
             last == 2);
    type(field, L"   ");
    press(field, VK_RETURN);
    expect_draft("   ");
    press(field, VK_ESCAPE);
    VF_CHECK(focused(root, list) == native_list && rows.revision() == 5);

    // A new row occupies the previous index. The first attempt writes nothing.
    type(rename(), L"Local");
    std::thread insert([&] {
        ModelItem incoming;
        incoming.key = "incoming";
        incoming.text = "Incoming";
        ModelChange change;
        VF_CHECK(rows.insert(0, incoming, change) == OK &&
                 change.revision == 6);
    });
    insert.join();
    press(field, VK_RETURN);
    expect_draft("Local");
    VF_CHECK(list.selection(selected) == OK && selected.index == 2 &&
             selected.item.key == "Build" && selected.revision == 6);
    ModelItem other;
    VF_CHECK(rows.item(1, other) == OK && other.key == "Design" &&
             other.text == "Design");
    click(menu.save_button);
    VF_CHECK(list.selection(selected) == OK && selected.item.text == "Local" &&
             selected.item.key == "Build" && selected.revision == 7);

    type(rename(), L"Moved");
    std::thread remove([&] {
        ModelChange change;
        VF_CHECK(rows.remove_if_revision(0, 7, change) == OK);
    });
    remove.join();
    click(menu.save_button);
    expect_draft("Moved");
    VF_CHECK(list.selection(selected) == OK && selected.index == 1 &&
             selected.item.key == "Build" && selected.item.text == "Local" &&
             selected.revision == 8);
    press(focused(root, menu.field), VK_RETURN);
    VF_CHECK(list.selection(selected) == OK && selected.revision == 9 &&
             selected.item.text == "Moved");

    // A concurrent edit cannot be replaced by a second Enter, even if the
    // old index and key still match. Cancelling retains the worker's value.
    type(rename(), L"Private");
    std::thread replace([&] {
        ModelChange change;
        ModelItem worker = selected.item;
        worker.text = "Shared";
        VF_CHECK(rows.update_if_revision(selected.index, worker,
                                         selected.revision, change) == OK);
    });
    replace.join();
    press(field, VK_RETURN);
    press(field, VK_RETURN);
    expect_draft("Private");
    click(menu.cancel_button);
    VF_CHECK(list.selection(selected) == OK && selected.item.text == "Shared" &&
             selected.revision == 10);

    // Deleting the target while editing leaves a recoverable draft.
    type(rename(), L"Recovered");
    std::thread erase([&] {
        ModelChange change;
        VF_CHECK(rows.remove_if_revision(selected.index, selected.revision,
                                         change) == OK);
    });
    erase.join();
    press(field, VK_RETURN);
    press(field, VK_RETURN);
    expect_draft("Recovered");
    std::string label;
    VF_CHECK(rows.revision() == 11 && list.selection(selected) == STALE &&
             menu.save_button.text(label) == OK && label == "Save copy");
    click(menu.save_button);
    VF_CHECK(list.selection(selected) == OK &&
             selected.item.text == "Recovered" && selected.item.key == "12" &&
             selected.index == 0 && selected.revision == 12 &&
             rows.item(1, other) == OK && other.key == "Design" &&
             rows.item(2, other) == OK && other.key == "Test");
    VF_CHECK(menu.activate("remove") == OK &&
             menu.activate("rename") == STALE &&
             binding.applied_revision() == commands.revision() &&
             menu.activate("add") == OK);
    type(rename(), L"Uncommitted");
    VF_CHECK(window.close() == OK && window.wait_closed() == OK &&
             window.destruct() == OK && rows.revision() == 14 &&
             rows.item(0, other) == OK && other.text == "Item 14");
    std::vector<ModelChange> history;
    VF_CHECK(rows.changes_since(0, history) == OK && history.size() == 14);
    return 0;
}
