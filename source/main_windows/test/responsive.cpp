// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <limits>
#include <thread>
#include <view_ferry/button.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/scroll_view.hpp>

#include "../../control/src/control_backend.hpp"

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    constexpr auto OK = ErrorCode::SUCCESS;

#define CHECK(expr)                                                 \
    do {                                                            \
        if (!(expr)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); \
            return 1;                                               \
        }                                                           \
    } while (false)

    struct CustomItem : Control {
        Control* candidate = nullptr;
        ErrorCode mutation = OK;
        ErrorCode on_layout() noexcept override {
            if (candidate) {
                mutation = attach_child(*candidate);
            }
            return OK;
        }
        ErrorCode on_measure(int width,
                             ControlSize& result) const noexcept override {
            Theme current;
            auto status = theme(current);
            if (status == OK) {
                result = {width, static_cast<int>(current.font_size) +
                                     current.spacing};
            }
            return status;
        }
    };

    struct CountButton : Button {
        std::atomic<int> hits{0};
        void on_click(const ButtonClickEvent&) noexcept override { ++hits; }
    };

    // Resolve the target from the public geometry, not a guessed HWND offset.
    bool click_at(Control& parent, Control& child) {
        ControlPosition pos = {};
        ControlSize size = {};
        if (child.position(pos) != OK || child.size(size) != OK) {
            return false;
        }
        HWND root = Backend::get(parent)->window;
        POINT pt{pos.x + size.width / 2, pos.y + size.height / 2};
        HWND target = ChildWindowFromPointEx(root, pt, CWP_SKIPINVISIBLE);
        if (target != Backend::get(child)->window) {
            return false;
        }
        MapWindowPoints(root, target, &pt, 1);
        if (pt.x != size.width / 2 || pt.y != size.height / 2) {
            return false;
        }
        SendMessageW(target, WM_LBUTTONDOWN, MK_LBUTTON,
                     MAKELPARAM(pt.x, pt.y));
        SendMessageW(target, WM_LBUTTONUP, 0, MAKELPARAM(pt.x, pt.y));
        return true;
    }

    struct HoverProbe : control_detail::ExtensionRequest {
        explicit HoverProbe(Control& target) : host(*Backend::get(target)) {}
        Backend& host;
        ErrorCode apply() noexcept override {
            // Drive logical time inside one UI turn, independent of the
            // physical cursor position and system timer granularity.
            host.tracking_mouse = true;
            host.hover_progress = 0;
            host.animate_hover();
            if (!host.animating || host.hover_progress != 0) {
                return ErrorCode::INVALID_STATE;
            }
            host.hover_tick -= host.theme.transition_ms / 2;
            SendMessageW(host.window, WM_TIMER, Backend::HOVER_TIMER, 0);
            if (!host.animating || host.hover_progress < 0.49f ||
                host.hover_color(0, 0xFFFFFF) == 0xFFFFFF) {
                return ErrorCode::INVALID_STATE;
            }
            host.tracking_mouse = false;
            host.animate_hover();
            host.hover_tick -= host.theme.transition_ms;
            SendMessageW(host.window, WM_TIMER, Backend::HOVER_TIMER, 0);
            return !host.animating && host.hover_progress == 0
                       ? OK
                       : ErrorCode::INVALID_STATE;
        }
    };

    // Pin a single native frame and sample unoccupied pixels on its UI thread.
    struct Probe : control_detail::ExtensionRequest {
        explicit Probe(Control& target) : host(*Backend::get(target)) {}
        Backend& host;
        COLORREF background = CLR_INVALID;
        COLORREF edge = CLR_INVALID;
        float dpi = 0;
        ErrorCode apply() noexcept override {
            InvalidateRect(host.window, nullptr, FALSE);
            UpdateWindow(host.window);
            auto dc = GetDC(host.window);
            if (!dc || !host.d2d_target) {
                if (dc) ReleaseDC(host.window, dc);
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            background = GetPixel(dc, 0, 0);
            edge = GetPixel(dc, host.size.width / 2, 1);
            ReleaseDC(host.window, dc);
            float y = 0;
            host.d2d_target->GetDpi(&dpi, &y);
            return OK;
        }
    };
}  // namespace

int main() {
    Theme theme;
    CountButton action;
    CustomItem custom, extra;
    Label label, other;
    Panel page;
    ScrollView viewport;
    MainWindows a, b;
    ControlSize narrow = {}, wide = {};
    CHECK(label.set_text(
              "A longer destination label that needs more than one line") ==
          OK);
    CHECK(label.measure(0, wide) == ErrorCode::INVALID_ARGUMENT);
    CHECK(label.measure(104, narrow) == OK && label.measure(720, wide) == OK);
    CHECK(narrow.height > wide.height);
    CHECK(a.set_theme(theme) == ErrorCode::NOT_CONSTRUCTED);
    CHECK(a.construct() == OK && b.construct() == OK);
    CHECK(a.set_size(520, 330) == OK && b.attach(other) == OK);
    theme = dark_theme();
    theme.font_size = std::numeric_limits<float>::quiet_NaN();
    CHECK(a.set_theme(theme) == ErrorCode::INVALID_ARGUMENT);
    CHECK(a.theme(theme) == OK && theme.background == light_theme().background);

    PanelFlowLayout layout;
    layout.mode = PanelLayoutMode::GRID;
    layout.columns = 2;
    layout.padding = {12, 12, 12, 12};
    layout.collapse_below = 400;
    CHECK(page.set_flow_layout(layout) == OK);
    CHECK(action.set_text("Confirm") == OK);
    CHECK(page.add_child(label) == OK && page.add_child(action) == OK);
    CHECK(viewport.set_auto_size(true) == OK);
    CHECK(custom.measure(100, wide) == OK && wide.height == 22);
    custom.candidate = &extra;
    CHECK(custom.set_error(true) == OK);
    CHECK(b.attach(custom) == OK);
    ObservationSnapshot snapshot;
    CHECK(b.observation_snapshot(snapshot) == OK);
    bool observed_error = false;
    for (const auto& item : snapshot.controls) {
        for (const auto& property : item.properties) {
            if (property.name == "error" && property.value == "true") {
                observed_error = true;
            }
        }
    }
    CHECK(observed_error);
    LayoutConstraints measured;
    measured.height = layout_content();
    measured.margin = {10, 5, 10, 5};
    CHECK(b.set_layout(custom, measured) == OK);
    CHECK(custom.mutation == ErrorCode::INVALID_STATE);
    CHECK(custom.size(wide) == OK && wide.height == 22);
    CHECK(a.set_theme(dark_theme()) == OK);
    CHECK(a.attach(viewport) == OK && a.set_layout(viewport, {}) == OK);
    CHECK(viewport.set_content(page) == OK && a.show() == OK);
    CHECK(action.theme(theme) == OK &&
          theme.background == dark_theme().background);
    CHECK(other.theme(theme) == OK &&
          theme.background == light_theme().background);
    HoverProbe animation(action);
    CHECK(Backend::run(&animation.host, animation) == OK);
    int count = 0;
    for (const int dpi : {96, 120, 144, 192}) {
        auto style = dpi == 120 ? light_theme() : dark_theme();
        style.font_size = dpi == 96 ? 14 : 18;
        style.spacing = dpi == 96 ? 6 : 10;
        style.transition_ms = 0;
        CHECK(a.set_theme(style) == OK);
        const HWND root = GetAncestor(Backend::get(action)->window, GA_ROOT);
        RECT rect = {};
        CHECK(GetWindowRect(root, &rect));
        SendMessageW(root, WM_DPICHANGED, MAKELPARAM(dpi, dpi),
                     reinterpret_cast<LPARAM>(&rect));
        for (unsigned width : {320u, 400u, 760u, 399u}) {
            CHECK(a.set_size(width, 330) == OK);
            ControlPosition first = {}, second = {};
            ControlSize size = {}, desired = {};
            CHECK(label.position(first) == OK && action.position(second) == OK);
            CHECK(label.size(size) == OK &&
                  label.measure(size.width, desired) == OK);
            CHECK(size.height >= desired.height);
            CHECK(width < 400
                      ? second.y >= first.y + size.height + style.spacing
                      : second.x >= first.x + size.width + style.spacing);
            CHECK(click_at(page, action) && action.hits == ++count);
        }
    }
    CHECK(action.set_error(true) == OK);
    Probe frame(action);
    CHECK(Backend::run(&frame.host, frame) == OK);
    CHECK(frame.dpi == 96 && frame.background == RGB(23, 27, 36));
    CHECK(frame.edge == RGB(255, 137, 147));
    CHECK(action.set_error(false) == OK);

    // The label change must schedule reflow even without a window resize.
    CHECK(label.set_text("Path") == OK);
    ControlPosition old = {}, next = {};
    CHECK(action.position(old) == OK);
    CHECK(label.set_text(std::string(100, 'W')) == OK);
    CHECK(action.position(next) == OK && next.y > old.y);

    std::atomic<bool> failed{false};
    std::thread worker([&] {
        for (int i = 0; i < 12; ++i) {
            if (a.set_theme(i % 2 ? light_theme() : dark_theme()) != OK) {
                failed = true;
            }
        }
    });
    for (int i = 0; i < 12; ++i) {
        if (a.set_size(i % 2 ? 620 : 300, 300) != OK) failed = true;
    }
    worker.join();
    CHECK(!failed && a.relayout() == OK);
    CHECK(a.close() == OK && b.close() == OK);
    CHECK(action.theme(theme) == OK &&
          theme.background == light_theme().background);
    return 0;
}
