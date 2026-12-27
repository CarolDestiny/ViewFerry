// SPDX-License-Identifier: Apache-2.0

#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <view_ferry/cairo_control.hpp>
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

    struct Surface final : CairoControl {
        std::atomic<bool> fail{false};
        std::atomic<bool> unexpected{false};
        std::atomic<unsigned> frames{0};
        std::atomic<unsigned> failed_frames{0};
        std::atomic<unsigned> portable_frames{0};

        void on_draw(const ControlDrawEvent&) noexcept override {
            ++portable_frames;
        }

        ErrorCode on_draw_cairo(const CairoDrawEvent& event) noexcept override {
            if (event.size.width != 90 || event.size.height != 80 ||
                !event.context) {
                unexpected = true;
                return ErrorCode::INVALID_STATE;
            }
            auto* cr = event.context;
            cairo_reset_clip(cr);
            cairo_set_source_rgb(cr, 1, 0, 0);
            cairo_paint(cr);
            cairo_set_source_rgb(cr, 0, 0, 1);
            cairo_rectangle(cr, 21, 17, 12, 10);
            cairo_fill(cr);
            cairo_translate(cr, 320, -99);
            cairo_move_to(cr, 0, 0);
            cairo_line_to(cr, 2, 2);
            if (fail) {
                // A poisoned callback context cannot poison later controls.
                cairo_restore(cr);
            }
            ++frames;
            return OK;
        }

        void on_draw_error(ErrorCode error) noexcept override {
            if (error != ErrorCode::WINDOW_OPERATION_FAILED) {
                unexpected = true;
            }
            ++failed_frames;
        }
    };

    struct Solid final : CairoControl {
        ErrorCode on_draw_cairo(const CairoDrawEvent& event) noexcept override {
            if (cairo_has_current_point(event.context)) {
                return ErrorCode::INVALID_STATE;
            }
            cairo_set_source_rgb(event.context, 0, 1, 0);
            cairo_paint(event.context);
            return OK;
        }
    };
}  // namespace

int main() {
    using view_ferry_test::wait_until;
    const auto title = "ViewFerry native Cairo " + std::to_string(getpid());
    view_ferry_test::NativeWindow native;
    Solid frame, sibling;
    Surface content;
    MainWindows window;
    VF_CHECK(native.ready() && frame.set_position({30, 24}) == OK &&
             frame.set_size({50, 35}) == OK &&
             content.set_position({-20, -15}) == OK &&
             content.set_size({90, 80}) == OK &&
             sibling.set_position({96, 20}) == OK &&
             sibling.set_size({42, 46}) == OK);
    VF_CHECK(window.construct() == OK && window.set_size(228, 120) == OK &&
             window.set_title(title) == OK && window.attach(frame) == OK &&
             window.attach(content, frame) == OK &&
             window.attach(sibling) == OK && window.show() == OK);
    VF_CHECK(wait_until([&] {
        return native.find(title) && native.is_mapped(true) &&
               native.has_color(35, 30, 0x0000ff) &&
               native.has_color(76, 50, 0xff0000) &&
               native.has_color(29, 27, light_theme().background) &&
               native.has_color(81, 52, light_theme().background) &&
               native.has_color(97, 22, 0x00ff00);
    }));
    VF_CHECK(content.frames && !content.failed_frames &&
             !content.portable_frames);
    content.fail = true;
    VF_CHECK(content.invalidate() == OK &&
             sibling.set_position({110, 30}) == OK);
    VF_CHECK(wait_until([&] {
        return content.failed_frames && native.has_color(145, 39, 0x00ff00) &&
               native.has_color(97, 22, light_theme().background);
    }));
    content.fail = false;
    VF_CHECK(window.detach(content) == OK && window.attach(content) == OK &&
             content.set_position({111, 4}) == OK);
    VF_CHECK(wait_until([&] {
        return native.has_color(135, 22, 0x0000ff) &&
               native.has_color(35, 30, 0x00ff00);
    }));
    VF_CHECK(!content.unexpected && !content.portable_frames);
    VF_CHECK(window.destruct() == OK);
    return 0;
}
