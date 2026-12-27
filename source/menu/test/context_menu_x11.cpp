// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <cstring>
#include <view_ferry/context_menu.hpp>
#include <view_ferry/main_windows.hpp>

#include "../../main_windows/test/x11_test_window.hpp"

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

    struct Anchor final : Control {
        std::vector<MenuItem> items;
        std::vector<MenuItem> replacement;
        std::atomic<bool> change_on_layout{false};
        std::atomic<bool> check_layout_contract{false};
        std::atomic<unsigned> entered{0};
        std::atomic<unsigned> finished{0};
        std::atomic<ErrorCode> status{ErrorCode::INVALID_STATE};
        std::string selected = "unchanged";
        std::string layout_selection = "unchanged";
        ErrorCode layout_status = ErrorCode::SUCCESS;

        ErrorCode on_layout() noexcept override {
            if (check_layout_contract.exchange(false)) {
                layout_status =
                    ContextMenu::show(*this, {0, 0}, items, layout_selection);
            }
            if (change_on_layout.exchange(false)) {
                items.swap(replacement);
            }
            return OK;
        }

        bool on_context_menu(const ContextMenuEvent& event) noexcept override {
            ++entered;
            status = ContextMenu::show(*this, event.position, items, selected);
            ++finished;
            return true;
        }
    };
}  // namespace

int main(int argc, char** argv) {
    using namespace view_ferry;
    using namespace view_ferry_test;
    Anchor anchor;
    MainWindows window;
    NativeWindow native;
    anchor.items.resize(3);
    anchor.items[0].id = "blocked";
    anchor.items[0].text = "Unavailable";
    anchor.items[0].enabled = false;
    anchor.items[1].id = "separator";
    anchor.items[1].kind = MenuItemKind::SEPARATOR;
    anchor.items[1].enabled = false;
    anchor.items[2].id = "original";
    anchor.items[2].text = "Run & inspect";
    anchor.items[2].checked = true;
    anchor.replacement = anchor.items;
    anchor.replacement[2].id = "replacement";
    VF_CHECK(anchor.set_position({20, 20}) == OK &&
             anchor.set_size({140, 64}) == OK && window.construct() == OK &&
             window.set_title("X11 context menu probe") == OK &&
             window.attach(anchor) == OK && window.show() == OK &&
             anchor.focus() == OK && native.ready() && wait_until([&] {
                 return native.find("X11 context menu probe") &&
                        native.is_mapped(true);
             }));
    std::string selected = "unchanged";
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, anchor.items, selected) ==
                 ErrorCode::INVALID_STATE &&
             selected == "unchanged");
    anchor.check_layout_contract = true;
    VF_CHECK(anchor.set_size({145, 64}) == OK &&
             !anchor.check_layout_contract &&
             anchor.layout_status == ErrorCode::INVALID_STATE &&
             anchor.layout_selection == "unchanged");
    if (argc == 2 && std::strcmp(argv[1], "--contract") == 0) {
        VF_CHECK(window.destruct() == OK);
        return 0;
    }

    VF_CHECK(native.stroke(XK_F10, XCB_MOD_MASK_SHIFT) &&
             wait_until([&] { return anchor.entered == 1; }));
    // A synchronous layout request is processed from the modal loop.
    // Replacing the application list cannot change the open item's ID.
    anchor.change_on_layout = true;
    VF_CHECK(anchor.set_size({160, 64}) == OK && !anchor.change_on_layout &&
             anchor.finished == 0);
    VF_CHECK(native.stroke(XK_End) && native.stroke(XK_Return) &&
             wait_until([&] { return anchor.finished == 1; }) &&
             anchor.status == OK && anchor.selected == "original");

    VF_CHECK(native.click(45, 35, XCB_BUTTON_INDEX_3) &&
             wait_until([&] { return anchor.entered == 2; }));
    std::string title;
    // The popup starts at (45, 35). Click its third row, skipping the
    // disabled first command and the separator.
    Theme theme;
    VF_CHECK(window.title(title) == OK && anchor.finished == 1 &&
             window.theme(theme) == OK && wait_until([&] {
                 return native.has_color(65, 81, theme.border);
             }) &&
             native.click(65, 45) && native.click(65, 81) &&
             native.click(65, 35 + 1 + 2 * 30 + 10) &&
             wait_until([&] { return anchor.finished == 2; }) &&
             anchor.status == OK && anchor.selected == "replacement");

    VF_CHECK(native.click(45, 35, XCB_BUTTON_INDEX_3) &&
             wait_until([&] { return anchor.entered == 3; }));
    VF_CHECK(window.title(title) == OK && anchor.finished == 2 &&
             native.stroke(XK_Escape) &&
             wait_until([&] { return anchor.finished == 3; }) &&
             anchor.status == OK && anchor.selected.empty());

    VF_CHECK(anchor.focus() == OK &&
             native.stroke(XK_F10, XCB_MOD_MASK_SHIFT) &&
             wait_until([&] { return anchor.entered == 4; }));
    VF_CHECK(anchor.hide() == OK &&
             wait_until([&] { return anchor.finished == 4; }) &&
             anchor.status == OK && anchor.selected.empty());
    VF_CHECK(window.destruct() == OK);
    return 0;
}
