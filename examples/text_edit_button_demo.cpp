// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#else
#include "x11_test_window.hpp"
#endif

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <view_ferry/button.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/text_edit.hpp>

namespace {
    using namespace view_ferry;

    constexpr auto OK = ErrorCode::SUCCESS;

    class ReadButton : public Button {
    public:
        ReadButton(TextEdit& source, Label& result) noexcept
            : source_(source), result_(result) {}

        unsigned reads() const noexcept { return reads_.load(); }

    private:
        void on_click(const ButtonClickEvent&) noexcept override {
            std::string value;
            if (source_.text(value) == OK && result_.set_text(value) == OK) {
                std::printf("TextEdit value: %s\n", value.c_str());
                std::fflush(stdout);
                ++reads_;
            }
        }

        TextEdit& source_;
        Label& result_;
        std::atomic<unsigned> reads_{0};
    };

    bool build(MainWindows& window, TextEdit& field, ReadButton& button,
               Label& result) {
        return field.set_text("Type here") == OK &&
               button.set_text("Read field") == OK &&
               result.set_text("The value will appear here.") == OK &&
               window.construct() == OK &&
               window.set_title("ViewFerry | Read a field") == OK &&
               window.set_size(380, 196) == OK && window.attach(field) == OK &&
               window.attach(button) == OK && window.attach(result) == OK &&
               window.set_layout(field, {layout_pixels(24),
                                         layout_pixels(24),
                                         layout_pixels(24),
                                         {},
                                         layout_stretch(),
                                         layout_pixels(40)}) == OK &&
               window.set_layout(button, {layout_pixels(24),
                                          layout_pixels(80),
                                          {},
                                          {},
                                          layout_pixels(132),
                                          layout_pixels(40)}) == OK &&
               window.set_layout(result, {layout_pixels(24),
                                          layout_pixels(132),
                                          layout_pixels(24),
                                          {},
                                          layout_stretch(),
                                          layout_pixels(40)}) == OK &&
               window.relayout() == OK && field.select_all() == OK &&
               window.show() == OK && field.focus_if_unset() == OK;
    }

#ifdef _WIN32
    // The example uses ordinary references. Only this test subclass observes
    // the child HWND, so directed input never touches another process.
    class TestButton final : public ReadButton {
    public:
        using ReadButton::ReadButton;

        bool press() const noexcept {
            const auto target = handle_.load();
            DWORD_PTR ignored = 0;
            return target &&
                   SendMessageTimeoutW(target, WM_KEYDOWN, VK_RETURN, 1,
                                       SMTO_ABORTIFHUNG, 3000, &ignored) &&
                   SendMessageTimeoutW(target, WM_KEYUP, VK_RETURN, 0xc0000001u,
                                       SMTO_ABORTIFHUNG, 3000, &ignored);
        }

    private:
        void on_focus_gained() noexcept override { handle_.store(GetFocus()); }
        std::atomic<HWND> handle_{nullptr};
    };
#else
    class TestButton final : public ReadButton {
    public:
        using ReadButton::ReadButton;

        bool press() const {
            using view_ferry_test::wait_until;
            view_ferry_test::NativeWindow native;
            const auto before = reads();
            return native.ready() && wait_until([&] {
                       return native.find("ViewFerry | Read a field") &&
                              native.is_mapped(true);
                   }) &&
                   native.stroke(XK_Return) &&
                   wait_until([&] { return reads() > before; });
        }
    };
#endif

    bool smoke() {
        TextEdit field;
        Label result;
        TestButton button(field, result);
        MainWindows window;
        const std::string greeting =
            "\xe4\xbd\xa0\xe5\xa5\xbd\xe4\xb8\x96\xe7\x95\x8c";
        std::string displayed;
        return build(window, field, button, result) &&
               field.set_text(greeting) == OK && button.focus() == OK &&
               button.press() && button.reads() == 1 &&
               result.text(displayed) == OK && displayed == greeting &&
               button.press() && button.reads() == 2 &&
               result.text(displayed) == OK && displayed == greeting &&
               window.close() == OK && window.wait_closed() == OK &&
               window.destruct() == OK;
    }
}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--smoke") == 0) {
        return smoke() ? 0 : 1;
    }
    TextEdit field;
    Label result;
    ReadButton button(field, result);
    MainWindows window;
    return build(window, field, button, result) && window.wait_closed() == OK &&
                   window.destruct() == OK
               ? 0
               : 1;
}
