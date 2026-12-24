// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/scroll_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    struct ResponsiveContent final : Control {
        ErrorCode on_measure(int width,
                             ControlSize& size) const noexcept override {
            size = {width, width >= 180 ? 180 : 360};
            return ErrorCode::SUCCESS;
        }
    };

    struct FocusTarget final : Control {
        HWND native = nullptr;
        void on_focus_gained() noexcept override { native = GetFocus(); }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    const auto ok = ErrorCode::SUCCESS;
    ScrollView outer;
    ResponsiveContent outer_content;
    ScrollView inner;
    ResponsiveContent inner_content;
    FocusTarget target, sibling;
    MainWindows window;

    VF_CHECK(outer.set_size({280, 150}) == ok);
    VF_CHECK(outer.set_content_size({280, 650}) == ok);
    VF_CHECK(outer.set_content(outer_content) == ok);
    VF_CHECK(inner.set_size({210, 110}) == ok);
    VF_CHECK(inner.set_position({7, 270}) == ok);
    VF_CHECK(inner.set_auto_size(true) == ok);
    VF_CHECK(inner.set_content(inner_content) == ok);
    VF_CHECK(target.set_size({36, 26}) == ok);
    VF_CHECK(target.set_position({12, 210}) == ok);
    VF_CHECK(window.construct() == ok && window.attach(outer) == ok);
    VF_CHECK(window.attach(inner, outer_content) == ok);
    VF_CHECK(window.attach(target, inner_content) == ok);

    ControlSize extent = {};
    VF_CHECK(inner.content_size(extent) == ok && extent.width == 210 &&
             extent.height == 180);
    VF_CHECK(inner.set_size({120, 110}) == ok);
    VF_CHECK(inner.content_size(extent) == ok && extent.width == 120 &&
             extent.height == 360);
    VF_CHECK(window.show() == ok && target.focus() == ok && target.native);
    ControlPosition offset = {};
    VF_CHECK(inner.scroll_offset(offset) == ok && offset.x == 0 &&
             offset.y == 126);
    VF_CHECK(outer.scroll_offset(offset) == ok && offset.y == 230);
    bool focused = false;
    VF_CHECK(target.is_focused(focused) == ok && focused);

    UINT lines = 3;
    (void)SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    if (lines != 0) {
        const auto wheel = [&](short delta) {
            SendMessageW(target.native, WM_MOUSEWHEEL,
                         MAKEWPARAM(0, static_cast<WORD>(delta)), 0);
        };
        VF_CHECK(inner.set_scroll_offset({0, 0}) == ok);
        wheel(-WHEEL_DELTA / 2);
        VF_CHECK(inner.scroll_offset(offset) == ok && offset.y == 0);
        wheel(-WHEEL_DELTA / 2);
        VF_CHECK(inner.scroll_offset(offset) == ok && offset.y > 0);
        VF_CHECK(outer.scroll_offset(offset) == ok && offset.y == 230);

        VF_CHECK(inner.set_scroll_offset({0, 999}) == ok);
        wheel(-WHEEL_DELTA);
        VF_CHECK(inner.scroll_offset(offset) == ok && offset.y == 250);
        VF_CHECK(outer.scroll_offset(offset) == ok && offset.y > 230);
        VF_CHECK(target.is_focused(focused) == ok && focused);

        // Win32 may deliver the wheel to a focused sibling even though the
        // message coordinates point inside the nested viewport.
        VF_CHECK(outer.set_scroll_offset({0, 230}) == ok);
        VF_CHECK(inner.set_scroll_offset({0, 0}) == ok);
        VF_CHECK(sibling.set_size({55, 22}) == ok);
        VF_CHECK(sibling.set_position({170, 250}) == ok);
        VF_CHECK(window.attach(sibling, outer_content) == ok);
        VF_CHECK(sibling.focus() == ok && sibling.native);
        const auto root = GetAncestor(sibling.native, GA_ROOT);
        const auto viewport = GetParent(GetParent(target.native));
        POINT point = {10, 10};
        VF_CHECK(ClientToScreen(viewport, &point));
        const auto over_preview = [&](HWND receiver, short delta) {
            SendMessageW(receiver, WM_MOUSEWHEEL,
                         MAKEWPARAM(0, static_cast<WORD>(delta)),
                         MAKELPARAM(point.x, point.y));
        };
        over_preview(sibling.native, -WHEEL_DELTA / 2);
        VF_CHECK(inner.scroll_offset(offset) == ok && offset.y == 0);
        over_preview(root, -WHEEL_DELTA / 2);
        VF_CHECK(inner.scroll_offset(offset) == ok && offset.y > 0);
        VF_CHECK(outer.scroll_offset(offset) == ok && offset.y == 230);
        VF_CHECK(inner.set_scroll_offset({0, 250}) == ok);
        over_preview(sibling.native, -WHEEL_DELTA);
        VF_CHECK(inner.scroll_offset(offset) == ok && offset.y == 250);
        VF_CHECK(outer.scroll_offset(offset) == ok && offset.y > 230);
        VF_CHECK(sibling.is_focused(focused) == ok && focused);
        VF_CHECK(window.detach(sibling) == ok);
    }

    VF_CHECK(inner.set_scroll_offset({0, 999}) == ok);
    VF_CHECK(inner.set_size({210, 190}) == ok);
    VF_CHECK(inner.content_size(extent) == ok && extent.width == 210 &&
             extent.height == 190);
    VF_CHECK(inner.scroll_offset(offset) == ok && offset.y == 0);
    VF_CHECK(inner.set_auto_size(false) == ok &&
             inner.set_size({120, 110}) == ok);
    VF_CHECK(inner.content_size(extent) == ok && extent.width == 210 &&
             extent.height == 190);
    VF_CHECK(inner.set_auto_size(true) == ok);
    VF_CHECK(inner.content_size(extent) == ok && extent.width == 120 &&
             extent.height == 360);
    VF_CHECK(inner.set_content_size({80, 90}) == ok);
    VF_CHECK(inner.set_size({220, 110}) == ok);
    VF_CHECK(inner.content_size(extent) == ok && extent.width == 80 &&
             extent.height == 90);
    VF_CHECK(inner.clear_content() == ErrorCode::INVALID_STATE);
    VF_CHECK(inner.has_content(focused) == ok && focused);
    VF_CHECK(window.detach(target) == ok);
    VF_CHECK(inner.clear_content() == ok);
    VF_CHECK(inner.has_content(focused) == ok && !focused);
    VF_CHECK(target.is_attached(focused) == ok && !focused);
    VF_CHECK(window.destruct() == ok);
    return 0;
}
