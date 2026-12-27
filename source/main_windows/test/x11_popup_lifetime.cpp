// SPDX-License-Identifier: Apache-2.0

#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <view_ferry/context_menu.hpp>
#include <view_ferry/main_windows.hpp>

#include "x11_test_window.hpp"

namespace {
    using namespace view_ferry;
    using view_ferry_test::NativeWindow;
    using view_ferry_test::wait_until;
    constexpr auto OK = ErrorCode::SUCCESS;

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

    struct Anchor final : Control {
        std::vector<MenuItem> items;
        std::atomic<bool> entered{false};
        std::atomic<bool> returned{false};
        std::atomic<bool> destroyed{false};
        std::atomic<bool> early{false};
        std::string selection = "unchanged";
        ErrorCode status = ErrorCode::INVALID_STATE;

        bool on_context_menu(const ContextMenuEvent& event) noexcept override {
            entered = true;
            status = ContextMenu::show(*this, event.position, items, selection);
            returned = true;
            return true;
        }

        void on_destroy() noexcept override {
            early = entered && !returned;
            destroyed = true;
        }
    };

    enum class End { API, WM, WINDOW, DESTRUCT, HIDE, ITEM };

    bool exercise(End end) {
        Anchor anchor;
        MainWindows window;
        NativeWindow native;
        const auto title = "ViewFerry modal " + std::to_string(getpid());
        anchor.items.resize(32);
        for (std::size_t i = 0; i < anchor.items.size(); ++i) {
            auto& item = anchor.items[i];
            item.id = std::to_string(i);
            item.text = "Task " + item.id;
        }
        anchor.items[1].enabled = false;
        VF_CHECK(native.ready() && anchor.set_size({200, 60}) == OK &&
                 window.construct() == OK && window.set_title(title) == OK &&
                 window.set_size(286, 176) == OK &&
                 window.attach(anchor) == OK && window.show() == OK &&
                 anchor.focus() == OK);
        VF_CHECK(wait_until(
            [&] { return native.find(title) && native.is_mapped(true); }));
        VF_CHECK(native.stroke(XK_Menu) &&
                 wait_until([&] { return anchor.entered.load(); }));
        std::string current;
        VF_CHECK(window.title(current) == OK && current == title &&
                 !anchor.returned);
        VF_CHECK(native.stroke(XK_Home));
        VF_CHECK(wait_until([&] {
            return native.has_color(145, 16, light_theme().selection);
        }));
        if (end == End::WM) {
            VF_CHECK(native.request_close());
        } else if (end == End::WINDOW) {
            auto* connection = native.connection();
            auto* error = xcb_request_check(
                connection,
                xcb_destroy_window_checked(connection, native.id()));
            VF_CHECK(!error);
        } else if (end == End::DESTRUCT) {
            VF_CHECK(window.destruct() == OK);
        } else {
            if (end == End::HIDE) {
                VF_CHECK(window.hide() == OK);
                VF_CHECK(wait_until([&] { return anchor.returned.load(); }));
            }
            if (end == End::ITEM) {
                VF_CHECK(native.wheel(136, 70, -120));
                VF_CHECK(native.click(136, 15));
                VF_CHECK(window.title(current) == OK && !anchor.returned);
                VF_CHECK(native.click(136, 46));
                VF_CHECK(wait_until([&] { return anchor.returned.load(); }));
            }
            VF_CHECK(window.close() == OK);
        }
        if (end != End::DESTRUCT) {
            VF_CHECK(window.wait_closed() == OK && window.destruct() == OK);
        }
        VF_CHECK(anchor.returned && anchor.destroyed && !anchor.early);
        VF_CHECK(anchor.status == OK);
        VF_CHECK(anchor.selection == (end == End::ITEM ? "2" : ""));
        VF_CHECK(window.construct() == OK && window.attach(anchor) == OK &&
                 window.destruct() == OK);
        return true;
    }
}  // namespace

int main() {
    for (const auto end : {End::API, End::WM, End::WINDOW, End::DESTRUCT,
                           End::HIDE, End::ITEM}) {
        if (!exercise(end)) {
            std::fprintf(stderr, "Menu lifetime case %d failed\n",
                         static_cast<int>(end));
            return 1;
        }
    }
    return 0;
}
