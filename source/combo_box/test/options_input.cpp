// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr unsigned TIMEOUT_MS = 1800;

    ModelItem item(const char* key, const char* text, bool enabled = true) {
        ModelItem result;
        result.key = key;
        result.text = text;
        result.enabled = enabled;
        return result;
    }

    class Probe final : public ComboBox {
    public:
        std::atomic<unsigned> choices{0};
        std::atomic<unsigned> edits{0};

        void expect_owner(DWORD thread) noexcept { thread_ = thread; }

        void check_actions(unsigned submits, unsigned cancels) const noexcept {
            VF_CHECK(submits_.load() == submits && cancels_.load() == cancels);
        }

    protected:
        void on_key_down(const KeyEvent& event) noexcept override {
            if (event.key == VK_F6 || event.key == VK_F7) {
                // Deliver both a populated and an empty preview on the
                // receiving UI thread, independent of the installed IME.
                const auto& preview = event.key == VK_F6 ? text_ : empty_;
                ComboBox::on_text_composition(
                    {TextCompositionPhase::UPDATE, preview});
                return;
            }
            ComboBox::on_key_down(event);
        }

        void on_selection_edited(std::size_t index) noexcept override {
            std::size_t current = NO_SELECTION;
            ModelItem selected;
            VF_CHECK(current_index(current) == OK && current == index &&
                     selected_item(selected) == OK && selected.enabled &&
                     !selected.key.empty());
            ++choices;
        }

        void on_text_edited(const std::string&) noexcept override { ++edits; }

        void on_submit() noexcept override {
            check_thread();
            ++submits_;
        }

        void on_cancel() noexcept override {
            check_thread();
            ++cancels_;
        }

    private:
        void check_thread() noexcept {
            VF_CHECK(GetCurrentThreadId() == thread_);
            std::string committed;
            VF_CHECK(text(committed) == OK && committed == "Third");
        }

        const std::string text_ = "\xe6\x8b\xbc";
        const std::string empty_;
        DWORD thread_ = 0;
        std::atomic<unsigned> submits_{0};
        std::atomic<unsigned> cancels_{0};
    };

    BOOL CALLBACK find_popup(HWND window, LPARAM output) noexcept {
        wchar_t name[24] = {};
        if (IsWindowVisible(window) && GetClassNameW(window, name, 24) &&
            lstrcmpW(name, L"#32768") == 0) {
            *reinterpret_cast<HWND*>(output) = window;
            return FALSE;
        }
        return TRUE;
    }

    GUITHREADINFO current_gui(DWORD thread) noexcept {
        GUITHREADINFO info = {};
        info.cbSize = sizeof(info);
        VF_CHECK(GetGUIThreadInfo(thread, &info));
        return info;
    }

    template <class Condition>
    void wait_until(const char* step, Condition condition) noexcept {
        const auto start = GetTickCount();
        while (!condition()) {
            if (GetTickCount() - start >= TIMEOUT_MS) {
                std::fprintf(stderr, "Timed out waiting for %s\n", step);
                std::fflush(stderr);
                std::_Exit(1);
            }
            Sleep(5);
        }
    }

    HMENU wait_for_popup(HWND owner, DWORD thread) noexcept {
        HMENU menu = nullptr;
        wait_until("the native popup to appear", [&] {
            const auto info = current_gui(thread);
            if (!(info.flags & GUI_POPUPMENUMODE) ||
                info.hwndMenuOwner != owner || info.hwndFocus != owner) {
                return false;
            }
            HWND popup = nullptr;
            EnumThreadWindows(thread, find_popup,
                              reinterpret_cast<LPARAM>(&popup));
            MENUBARINFO bar = {};
            bar.cbSize = sizeof(bar);
            if (popup && GetMenuBarInfo(popup, OBJID_CLIENT, 0, &bar) &&
                GetMenuItemCount(bar.hMenu) == 4) {
                menu = bar.hMenu;
                return true;
            }
            return false;
        });
        return menu;
    }

    int highlighted(HMENU menu) noexcept {
        const auto count = GetMenuItemCount(menu);
        for (int row = 0; row < count; ++row) {
            const auto state = GetMenuState(menu, row, MF_BYPOSITION);
            if (state != static_cast<UINT>(-1) && (state & MF_HILITE)) {
                return row;
            }
        }
        return -1;
    }

    void navigate_popup(HWND owner, HMENU menu, int target) {
        auto row = highlighted(menu);
        const auto count = GetMenuItemCount(menu);
        for (int step = 0; row != target && step < count; ++step) {
            const auto previous = row;
            const bool backwards = row > target;
            const UINT key = backwards ? VK_UP : VK_DOWN;
            const LPARAM scan = backwards ? 0x01480001 : 0x01500001;
            VF_CHECK(PostMessageW(owner, WM_KEYDOWN, key, scan));
            wait_until("the highlighted menu row to change", [&] {
                row = highlighted(menu);
                return row >= 0 && row != previous;
            });
        }
        VF_CHECK(row == target);
    }

    void send(HWND target, UINT message, WPARAM w, LPARAM l) noexcept {
        DWORD_PTR ignored = 0;
        VF_CHECK(SendMessageTimeoutW(target, message, w, l,
                                     SMTO_ABORTIFHUNG | SMTO_BLOCK, TIMEOUT_MS,
                                     &ignored));
    }

    void key(HWND child, WPARAM value) noexcept {
        send(child, WM_KEYDOWN, value, 1);
        send(child, WM_KEYUP, value, static_cast<LPARAM>(0xc0000001u));
    }

    void expect_value(const ComboBox& combo, std::size_t index,
                      const std::string& text) {
        std::size_t selected = ComboBox::NO_SELECTION;
        std::string actual;
        VF_CHECK(combo.current_index(selected) == OK && selected == index &&
                 combo.text(actual) == OK && actual == text);
    }

    void check_form_keys(Probe& combo, HWND child, DWORD thread) {
        combo.expect_owner(thread);
        VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_RETURN, 0x001c0001));
        VF_CHECK(wait_for_popup(child, thread));
        VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_ESCAPE, 0x00010001));
        wait_until("Escape to close the read-only menu", [&] {
            return !(current_gui(thread).flags & GUI_INMENUMODE);
        });
        // Flush the UI queue after the nested popup loop returns.
        expect_value(combo, 2, "Third");
        combo.check_actions(0, 0);
        key(child, VK_ESCAPE);
        combo.check_actions(0, 1);

        VF_CHECK(combo.set_editable(true) == OK);
        key(child, VK_RETURN);
        send(child, WM_CHAR, 0x0d, 1);
        key(child, VK_ESCAPE);
        send(child, WM_CHAR, 0x1b, 1);
        combo.check_actions(1, 2);

        send(child, WM_KEYDOWN, VK_RETURN, (1L << 30) | 1);
        send(child, WM_KEYDOWN, VK_ESCAPE, (1L << 30) | 1);
        for (WPARAM modifier : {VK_SHIFT, VK_CONTROL}) {
            send(child, WM_KEYDOWN, modifier, 1);
            key(child, VK_RETURN);
            key(child, VK_ESCAPE);
            send(child, WM_KEYUP, modifier, static_cast<LPARAM>(0xc0000001u));
        }
        send(child, WM_SYSKEYDOWN, VK_RETURN, (1L << 29) | 1);
        send(child, WM_SYSKEYDOWN, VK_ESCAPE, (1L << 29) | 1);
        combo.check_actions(1, 2);

        for (const auto begin : {VK_F6, VK_F7}) {
            key(child, begin);
            key(child, VK_RETURN);
            key(child, VK_ESCAPE);
            key(child, VK_PROCESSKEY);
            combo.check_actions(1, 2);
            send(child, WM_IME_ENDCOMPOSITION, 0, 0);
        }

        VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_F4, 1));
        const HMENU menu = wait_for_popup(child, thread);
        navigate_popup(child, menu, 2);
        VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_RETURN, 0x001c0001));
        wait_until("Enter to close the editable menu", [&] {
            return !(current_gui(thread).flags & GUI_INMENUMODE);
        });
        expect_value(combo, 2, "Third");
        combo.check_actions(1, 2);

        for (WPARAM modifier : {VK_SHIFT, VK_CONTROL}) {
            send(child, WM_KEYDOWN, modifier, 1);
        }
        VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_F4, 1));
        VF_CHECK(wait_for_popup(child, thread));
        for (WPARAM modifier : {VK_SHIFT, VK_CONTROL}) {
            VF_CHECK(PostMessageW(child, WM_KEYUP, modifier,
                                  static_cast<LPARAM>(0xc0000001u)));
        }
        VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_ESCAPE, 0x00010001));
        wait_until("Escape to close the editable menu", [&] {
            return !(current_gui(thread).flags & GUI_INMENUMODE);
        });
        expect_value(combo, 2, "Third");
        combo.check_actions(1, 2);

        key(child, VK_RETURN);
        key(child, VK_ESCAPE);
        combo.check_actions(2, 3);
        VF_CHECK(combo.set_editable(false) == OK);
    }
}  // namespace

int main() {
    Probe combo;
    MainWindows window;
    const auto first = item("first", "First");
    const auto blocked = item("disabled", "Unavailable", false);
    const auto third = item("third", "Third");
    const auto last = item("last", "Disabled tail", false);

    std::fprintf(stderr, "construct\n");
    VF_CHECK(combo.set_options({first, blocked, third, last}) == OK);
    VF_CHECK(combo.set_current_index(0) == OK);
    VF_CHECK(combo.set_position({14, 14}) == OK);
    VF_CHECK(combo.set_size({190, 40}) == OK);
    VF_CHECK(window.construct() == OK);
    const auto title = std::wstring(L"ViewFerry keyed combo ") +
                       std::to_wstring(GetCurrentProcessId());
    VF_CHECK(window.set_title(std::string(title.begin(), title.end())) == OK);
    VF_CHECK(window.attach(combo) == OK && window.show() == OK);
    VF_CHECK(combo.focus() == OK);
    const auto top = FindWindowW(L"ViewFerry.MainWindows", title.c_str());
    VF_CHECK(top);
    const auto child = GetWindow(top, GW_CHILD);
    DWORD pid = 0;
    const auto thread = GetWindowThreadProcessId(child, &pid);
    VF_CHECK(child && thread && pid == GetCurrentProcessId());

    std::fprintf(stderr, "native arrows\n");
    key(child, VK_DOWN);
    expect_value(combo, 2, "Third");
    key(child, VK_RIGHT);
    expect_value(combo, 0, "First");
    key(child, VK_UP);
    expect_value(combo, 2, "Third");
    key(child, VK_LEFT);
    expect_value(combo, 0, "First");
    VF_CHECK(combo.choices == 4 && combo.edits == 0);

    std::fprintf(stderr, "native popup\n");
    const auto renamed = item("first", "Renamed first");
    VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_F4, 1));
    const HMENU menu = wait_for_popup(child, thread);
    const auto selected = GetMenuState(menu, 0, MF_BYPOSITION);
    const auto unavailable = GetMenuState(menu, 1, MF_BYPOSITION);
    const auto available = GetMenuState(menu, 2, MF_BYPOSITION);
    VF_CHECK(selected != static_cast<UINT>(-1) && (selected & MF_CHECKED));
    VF_CHECK(unavailable != static_cast<UINT>(-1) &&
             (unavailable & (MF_GRAYED | MF_DISABLED)));
    VF_CHECK(available != static_cast<UINT>(-1) &&
             !(available & (MF_GRAYED | MF_DISABLED)));
    navigate_popup(child, menu, 2);
    VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_RETURN, 0x001c0001));
    wait_until("Enter to apply the selected choice", [&] {
        return !(current_gui(thread).flags & GUI_INMENUMODE) &&
               combo.choices == 5;
    });
    send(child, WM_KEYUP, VK_RETURN, static_cast<LPARAM>(0xc01c0001u));
    expect_value(combo, 2, "Third");

    std::fprintf(stderr, "form keys\n");
    check_form_keys(combo, child, thread);
    VF_CHECK(combo.choices == 5 && combo.edits == 0);

    std::fprintf(stderr, "replace open menu\n");
    VF_CHECK(combo.set_current_index(0) == OK);
    VF_CHECK(PostMessageW(child, WM_KEYDOWN, VK_F4, 1));
    VF_CHECK(wait_for_popup(child, thread));
    VF_CHECK(combo.set_options({blocked, third, renamed, last}) == OK);
    wait_until("the replaced menu to close",
               [&] { return !(current_gui(thread).flags & GUI_INMENUMODE); });
    send(child, WM_KEYUP, VK_F4, static_cast<LPARAM>(0xc0000001u));
    expect_value(combo, 2, "Renamed first");
    VF_CHECK(combo.choices == 5 && combo.edits == 0);

    std::fprintf(stderr, "cancel pressed gesture\n");
    // A release from before replacement must neither open the new list nor
    // deliver a selection from the old one.
    send(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(30, 18));
    VF_CHECK(current_gui(thread).hwndCapture == child);
    VF_CHECK(combo.set_options({renamed, blocked, third}) == OK);
    VF_CHECK(current_gui(thread).hwndCapture != child);
    send(child, WM_LBUTTONUP, 0, MAKELPARAM(30, 18));
    VF_CHECK(!(current_gui(thread).flags & GUI_INMENUMODE));
    expect_value(combo, 0, "Renamed first");
    VF_CHECK(combo.choices == 5 && combo.edits == 0);

    std::fprintf(stderr, "discard stale UTF16\n");
    VF_CHECK(combo.set_editable(true) == OK &&
             combo.set_text("free form") == OK);
    send(child, WM_CHAR, 0xd83d, 1);
    VF_CHECK(combo.set_options({blocked, third, renamed}) == OK);
    send(child, WM_CHAR, 0xde00, 1);
    expect_value(combo, ComboBox::NO_SELECTION, "free form");
    VF_CHECK(combo.choices == 5 && combo.edits == 0);

    std::fprintf(stderr, "all disabled\n");
    VF_CHECK(combo.set_options({blocked, last}) == OK);
    key(child, VK_DOWN);
    key(child, VK_UP);
    expect_value(combo, ComboBox::NO_SELECTION, "free form");
    VF_CHECK(combo.choices == 5 && combo.edits == 0);

    std::fprintf(stderr, "observe and close\n");
    ObservationSnapshot snapshot;
    VF_CHECK(window.observation_snapshot(snapshot) == OK &&
             snapshot.controls.size() == 1);
    bool text_observed = false;
    for (const auto& property : snapshot.controls.front().properties) {
        if (property.name == "text") {
            VF_CHECK(property.value == "free form");
            text_observed = true;
        }
    }
    VF_CHECK(text_observed && window.close() == OK &&
             window.wait_closed() == OK && window.destruct() == OK);
    return 0;
}
