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
    constexpr char TITLE[] = "ViewFerry X11 text editing";
    constexpr char INITIAL[] = "A\xe4\xbd\xa0\xf0\x9f\xa6\x84";
    constexpr char SHORTENED[] = "A\xe4\xbd\xa0";

    class Edit final : public TextEdit {
    public:
        std::atomic<unsigned> edits{0};
        std::atomic<unsigned> submits{0};
        std::atomic<unsigned> cancels{0};

    private:
        void on_text_edited(const std::string& value) noexcept override {
            std::string current;
            VF_CHECK(text(current) == OK && current == value);
            ++edits;
        }
        void on_submit() noexcept override { ++submits; }
        void on_cancel() noexcept override { ++cancels; }
    };

    bool value_is(const TextEdit& edit, const std::string& value) {
        std::string readback;
        return edit.text(readback) == OK && readback == value;
    }

    bool selection_is(const TextEdit& edit, std::size_t start,
                      std::size_t end) noexcept {
        std::size_t actual_start = 0;
        std::size_t actual_end = 0;
        return edit.selection(actual_start, actual_end) == OK &&
               actual_start == start && actual_end == end;
    }

    bool published(const MainWindows& window, const std::string& text) {
        ObservationSnapshot state;
        if (window.observation_snapshot(state) != OK) {
            return false;
        }
        for (const auto& node : state.controls) {
            if (node.type == "text_edit") {
                for (const auto& property : node.properties) {
                    if (property.name == "text" && property.value == text) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    void test_pointer(const NativeWindow& native, Edit& edit) {
        VF_CHECK(native.click(312, 40));
        VF_CHECK(wait_until([&] { return selection_is(edit, 3, 3); }));
        VF_CHECK(native.pointer(XCB_BUTTON_PRESS, 312, 40) &&
                 native.pointer(XCB_MOTION_NOTIFY, 25, 40) &&
                 native.pointer(XCB_BUTTON_RELEASE, 25, 40));
        VF_CHECK(wait_until([&] { return selection_is(edit, 0, 3); }));
        VF_CHECK(native.click(25, 40));
        VF_CHECK(wait_until([&] { return selection_is(edit, 0, 0); }));

        const std::string long_value(100, 'M');
        VF_CHECK(edit.reset_text(long_value) == OK);
        VF_CHECK(native.click(28, 40) && wait_until([&] {
                     std::size_t start = 0;
                     std::size_t end = 0;
                     return edit.selection(start, end) == OK && start == end &&
                            start > 0 && start < long_value.size();
                 }));
        VF_CHECK(edit.reset_text(INITIAL) == OK && edit.edits == 0);
    }

    void test_selection_paint(const NativeWindow& native, Edit& edit) {
        const auto initial = native.pixels(32, 24, 100, 32);
        VF_CHECK(!initial.empty() && edit.select_all() == OK);
        VF_CHECK(wait_until([&] {
            const auto selected = native.pixels(32, 24, 100, 32);
            return selected.size() == initial.size() && selected != initial;
        }));
        VF_CHECK(edit.set_selection(3, 3) == OK && wait_until([&] {
                     return native.pixels(32, 24, 100, 32) == initial;
                 }));
    }

    void test_keys(const NativeWindow& native, MainWindows& window, Edit& edit,
                   Edit& second) {
        VF_CHECK(native.stroke(XK_Home) &&
                 wait_until([&] { return selection_is(edit, 0, 0); }));
        VF_CHECK(native.stroke(XK_End, XCB_MOD_MASK_SHIFT) &&
                 wait_until([&] { return selection_is(edit, 0, 3); }));
        VF_CHECK(native.stroke(XK_Left, XCB_MOD_MASK_SHIFT) &&
                 wait_until([&] { return selection_is(edit, 0, 2); }));
        VF_CHECK(native.stroke(XK_Right) &&
                 wait_until([&] { return selection_is(edit, 2, 2); }));
        VF_CHECK(native.stroke(XK_Delete) &&
                 wait_until([&] { return value_is(edit, SHORTENED); }));
        VF_CHECK(selection_is(edit, 2, 2) && published(window, SHORTENED));
        VF_CHECK(native.stroke(XK_z, XCB_MOD_MASK_CONTROL) &&
                 wait_until([&] { return value_is(edit, INITIAL); }));
        VF_CHECK(native.stroke(XK_y, XCB_MOD_MASK_CONTROL) &&
                 wait_until([&] { return value_is(edit, SHORTENED); }));
        VF_CHECK(native.stroke(XK_BackSpace) &&
                 wait_until([&] { return value_is(edit, "A"); }));
        VF_CHECK(native.stroke(XK_a, XCB_MOD_MASK_CONTROL) &&
                 wait_until([&] { return selection_is(edit, 0, 1); }));
        VF_CHECK(native.stroke(XK_b, XCB_MOD_MASK_SHIFT) &&
                 wait_until([&] { return value_is(edit, "B"); }));
        VF_CHECK(native.stroke(XK_c) &&
                 wait_until([&] { return value_is(edit, "Bc"); }));
        VF_CHECK(edit.edits == 6 && published(window, "Bc"));

        VF_CHECK(native.stroke(XK_Return, XCB_MOD_MASK_CONTROL) &&
                 native.stroke(XK_Escape, XCB_MOD_MASK_SHIFT) &&
                 native.stroke(XK_Return) && native.stroke(XK_Escape) &&
                 wait_until([&] {
                     return edit.submits.load() >= 1 &&
                            edit.cancels.load() >= 1;
                 }));
        VF_CHECK(edit.submits == 1 && edit.cancels == 1);
        VF_CHECK(native.stroke(XK_Tab) && native.stroke(XK_p) &&
                 wait_until([&] { return value_is(second, "p"); }));
        VF_CHECK(value_is(edit, "Bc") && second.edits == 1);
        VF_CHECK(native.stroke(XK_Tab, XCB_MOD_MASK_SHIFT) &&
                 native.stroke(XK_r) &&
                 wait_until([&] { return value_is(edit, "Bcr"); }));
        VF_CHECK(edit.edits == 7);
    }
}  // namespace

int main() {
    Edit first, second;
    MainWindows window;
    VF_CHECK(
        window.construct() == OK && window.set_title(TITLE) == OK &&
        window.set_size(360, 160) == OK && first.set_position({24, 18}) == OK &&
        second.set_position({24, 80}) == OK &&
        first.set_size({308, 44}) == OK && second.set_size({308, 44}) == OK &&
        first.set_text(INITIAL) == OK && window.attach(first) == OK &&
        window.attach(second) == OK && window.show() == OK &&
        first.focus() == OK);
    NativeWindow native;
    VF_CHECK(wait_until([&] { return native.find(TITLE); }));
    VF_CHECK(wait_until(
        [&] { return native.has_color(302, 38, light_theme().surface); }));
    test_selection_paint(native, first);
    test_pointer(native, first);
    test_keys(native, window, first, second);

    // A value with embedded NUL still exposes and edits the following code
    // point. Pango must not truncate the rendered value at the NUL.
    const std::string nul_value("Z\0y", 3);
    VF_CHECK(first.reset_text(nul_value) == OK);
    VF_CHECK(native.click(312, 40) &&
             wait_until([&] { return selection_is(first, 3, 3); }));
    VF_CHECK(native.stroke(XK_BackSpace) && wait_until([&] {
                 return value_is(first, std::string("Z\0", 2));
             }));
    VF_CHECK(window.close() == OK && window.wait_closed() == OK &&
             window.destruct() == OK);
    return 0;
}
