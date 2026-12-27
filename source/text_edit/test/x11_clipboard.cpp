// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/text_edit.hpp>

#include "x11_test_window.hpp"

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
    using view_ferry_test::NativeWindow;
    using view_ferry_test::wait_until;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr char SOURCE_TITLE[] = "ViewFerry X11 clipboard source";
    constexpr char TARGET_TITLE[] = "ViewFerry X11 clipboard target";
    constexpr char UNICODE[] = "\xe4\xbd\xa0\xf0\x9f\xa6\x84";

    class Edit final : public TextEdit {
    public:
        std::atomic<unsigned> edits{0};

    private:
        void on_text_edited(const std::string& value) noexcept override {
            std::string current;
            VF_CHECK(text(current) == OK && current == value);
            ++edits;
        }
    };

    bool value_is(const Edit& edit, const std::string& expected) {
        std::string value;
        return edit.text(value) == OK && value == expected;
    }

    bool selection_is(const Edit& edit, std::size_t start,
                      std::size_t end) noexcept {
        std::size_t a = 0;
        std::size_t b = 0;
        return edit.selection(a, b) == OK && start == a && end == b;
    }

    void mount(MainWindows& window, Edit& field, const std::string& title) {
        VF_CHECK(window.construct() == OK && window.set_title(title) == OK &&
                 window.set_size(290, 110) == OK &&
                 field.set_position({20, 18}) == OK &&
                 field.set_size({250, 44}) == OK &&
                 window.attach(field) == OK && window.show() == OK);
    }

    void stop(MainWindows& window) {
        VF_CHECK(window.close() == OK && window.wait_closed() == OK &&
                 window.destruct() == OK);
    }
}  // namespace

int main() {
    // CTest starts this process in its own Xvfb. The two owners connect to
    // that server and exchange a native CLIPBOARD selection.
    Edit source, target;
    MainWindows first, second;
    mount(first, source, SOURCE_TITLE);
    mount(second, target, TARGET_TITLE);
    VF_CHECK(source.set_text(std::string("A") + UNICODE + "Z") == OK &&
             target.set_text("[]") == OK && target.set_selection(1, 1) == OK &&
             target.paste() == ErrorCode::WINDOW_OPERATION_FAILED &&
             value_is(target, "[]") && selection_is(target, 1, 1));

    VF_CHECK(source.set_selection(1, 3) == OK &&
             source.copy_selection() == OK && target.paste() == OK &&
             value_is(target, std::string("[") + UNICODE + "]") &&
             selection_is(target, 3, 3) && target.edits == 0);
    VF_CHECK(source.cut_selection() == OK && value_is(source, "AZ") &&
             selection_is(source, 1, 1) && source.edits == 0);
    VF_CHECK(source.undo() == OK &&
             value_is(source, std::string("A") + UNICODE + "Z") &&
             selection_is(source, 1, 3));
    VF_CHECK(target.undo() == OK && value_is(target, "[]"));

    NativeWindow native;
    VF_CHECK(wait_until([&] { return native.find(TARGET_TITLE); }) &&
             target.focus() == OK && target.select_all() == OK);
    VF_CHECK(native.stroke(XK_v, XCB_MOD_MASK_CONTROL) &&
             wait_until([&] { return target.edits == 1; }) &&
             value_is(target, UNICODE));
    VF_CHECK(target.select_all() == OK &&
             native.stroke(XK_x, XCB_MOD_MASK_CONTROL) &&
             wait_until([&] { return target.edits == 2; }) &&
             value_is(target, ""));
    VF_CHECK(source.reset_text("fallback") == OK && source.select_all() == OK &&
             source.paste() == OK && value_is(source, UNICODE));

    // A rejected cut must preserve text, selection and the clipboard's
    // preceding value. It must not consume a history slot.
    VF_CHECK(source.reset_text(std::string("a\0b", 3)) == OK &&
             source.select_all() == OK &&
             source.cut_selection() == ErrorCode::INVALID_ARGUMENT &&
             value_is(source, std::string("a\0b", 3)) &&
             selection_is(source, 0, 3) &&
             source.undo() == ErrorCode::INVALID_STATE &&
             target.paste() == OK && value_is(target, UNICODE));

    stop(second);
    stop(first);
    return 0;
}
