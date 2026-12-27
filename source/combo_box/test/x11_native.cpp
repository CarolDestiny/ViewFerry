// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <view_ferry/combo_box.hpp>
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
    constexpr char TITLE[] = "ViewFerry X11 combo input";
    constexpr char UNICODE[] = "\xe4\xbd\xa0\xf0\x9f\xa6\x84";

    ModelItem choice(const char* key, const char* text, bool enabled = true) {
        ModelItem item;
        item.key = key;
        item.text = text;
        item.enabled = enabled;
        return item;
    }

    class Combo final : public ComboBox {
    public:
        std::atomic<unsigned> choices{0};
        std::atomic<unsigned> edits{0};
        std::atomic<unsigned> submits{0};
        std::atomic<unsigned> cancels{0};
        std::atomic<unsigned> opens{0};
        std::atomic<unsigned> returns{0};
        std::atomic<bool> track_next_key{false};

    private:
        void on_selection_edited(std::size_t index) noexcept override {
            std::size_t selected = NO_SELECTION;
            VF_CHECK(current_index(selected) == OK && index == selected);
            ++choices;
        }

        void on_text_edited(const std::string& edited) noexcept override {
            std::string value;
            VF_CHECK(text(value) == OK && value == edited);
            ++edits;
        }

        void on_submit() noexcept override { ++submits; }
        void on_cancel() noexcept override { ++cancels; }

        void on_key_down(const KeyEvent& event) noexcept override {
            const auto opening = track_next_key.exchange(false);
            if (opening) {
                ++opens;
            }
            ComboBox::on_key_down(event);
            if (opening) {
                ++returns;
            }
        }
    };

    bool selected(const ComboBox& combo, std::size_t index,
                  const std::string& text) {
        std::size_t current = ComboBox::NO_SELECTION;
        std::string actual;
        return combo.current_index(current) == OK && current == index &&
               combo.text(actual) == OK && actual == text;
    }

    void begin_popup(const NativeWindow& native, Combo& combo,
                     xcb_keysym_t key) {
        const auto calls = combo.opens.load();
        VF_CHECK(combo.returns == calls);
        combo.track_next_key = true;
        VF_CHECK(native.stroke(key) &&
                 wait_until([&] { return combo.opens > calls; }));
        // The locked query completes inside the window's nested message loop.
        // A returned callback would mean the menu never opened or closed early.
        std::size_t current = ComboBox::NO_SELECTION;
        VF_CHECK(combo.current_index(current) == OK && combo.returns == calls);
    }

    void finish_popup(Combo& combo, unsigned done) {
        VF_CHECK(wait_until([&] { return combo.returns == done; }));
    }
}  // namespace

int main() {
    Combo combo;
    TextEdit clipboard;
    MainWindows window;
    const auto first = choice("first", "First");
    const auto disabled = choice("disabled", "Unavailable", false);
    const auto third = choice("third", UNICODE);
    VF_CHECK(window.construct() == OK && window.set_title(TITLE) == OK &&
             window.set_size(390, 175) == OK &&
             combo.set_position({22, 21}) == OK &&
             combo.set_size({250, 42}) == OK &&
             combo.set_options({first, disabled, third}) == OK &&
             combo.set_current_index(0) == OK &&
             clipboard.set_position({22, 83}) == OK &&
             clipboard.set_size({280, 42}) == OK &&
             window.attach(combo) == OK && window.attach(clipboard) == OK &&
             window.show() == OK && combo.focus() == OK);

    NativeWindow native;
    VF_CHECK(wait_until([&] { return native.find(TITLE); }));
    VF_CHECK(wait_until(
        [&] { return native.has_color(230, 37, light_theme().surface); }));
    VF_CHECK(native.stroke(XK_Down) &&
             wait_until([&] { return combo.choices == 1; }) &&
             selected(combo, 2, UNICODE));
    VF_CHECK(native.stroke(XK_Up) &&
             wait_until([&] { return combo.choices == 2; }) &&
             selected(combo, 0, "First"));

    VF_CHECK(combo.set_editable(true) == OK && combo.set_text(UNICODE) == OK);
    VF_CHECK(native.stroke(XK_BackSpace) &&
             wait_until([&] { return combo.edits == 1; }) &&
             selected(combo, ComboBox::NO_SELECTION, "\xe4\xbd\xa0"));
    VF_CHECK(native.stroke(XK_a, XCB_MOD_MASK_CONTROL) &&
             native.stroke(XK_t, XCB_MOD_MASK_SHIFT) &&
             wait_until([&] { return combo.edits == 2; }) &&
             selected(combo, ComboBox::NO_SELECTION, "T"));

    VF_CHECK(clipboard.set_text(std::string(UNICODE) + "\nsecond line") == OK &&
             clipboard.select_all() == OK && clipboard.copy_selection() == OK &&
             native.stroke(XK_a, XCB_MOD_MASK_CONTROL) &&
             native.stroke(XK_v, XCB_MOD_MASK_CONTROL) &&
             wait_until([&] { return combo.edits == 3; }) &&
             selected(combo, 2, UNICODE));
    VF_CHECK(native.stroke(XK_a, XCB_MOD_MASK_CONTROL) &&
             native.stroke(XK_x, XCB_MOD_MASK_CONTROL) &&
             wait_until([&] { return combo.edits == 4; }) &&
             selected(combo, ComboBox::NO_SELECTION, ""));
    VF_CHECK(clipboard.reset_text("") == OK && clipboard.paste() == OK);
    std::string pasted;
    VF_CHECK(clipboard.text(pasted) == OK && pasted == UNICODE);

    VF_CHECK(
        native.stroke(XK_Return, XCB_MOD_MASK_CONTROL) &&
        native.stroke(XK_Return) && native.stroke(XK_Escape) &&
        wait_until([&] { return combo.submits == 1 && combo.cancels == 1; }));
    VF_CHECK(combo.edits == 4 && combo.choices == 2);
    VF_CHECK(combo.set_editable(false) == OK &&
             combo.set_current_index(0) == OK);
    begin_popup(native, combo, XK_F4);
    VF_CHECK(native.stroke(XK_Down) && native.stroke(XK_Return));
    finish_popup(combo, 1);
    VF_CHECK(combo.choices == 3 && selected(combo, 2, UNICODE));

    begin_popup(native, combo, XK_Return);
    VF_CHECK(native.stroke(XK_Escape));
    finish_popup(combo, 2);
    VF_CHECK(combo.cancels == 1 && selected(combo, 2, UNICODE));

    begin_popup(native, combo, XK_F4);
    VF_CHECK(combo.set_options({choice("third", "Renamed"), disabled, first}) ==
             OK);
    finish_popup(combo, 3);
    VF_CHECK(combo.choices == 3 && selected(combo, 0, "Renamed"));

    VF_CHECK(native.click(260, 40) && wait_until([&] {
                 return native.has_color(242, 74, light_theme().selection);
             }));
    VF_CHECK(native.click(242, 110));
    VF_CHECK(combo.choices == 3 && selected(combo, 0, "Renamed"));
    VF_CHECK(native.click(242, 141) &&
             wait_until([&] { return combo.choices == 4; }) &&
             selected(combo, 2, "First"));

    VF_CHECK(window.close() == OK && window.wait_closed() == OK &&
             window.destruct() == OK);
    return 0;
}
