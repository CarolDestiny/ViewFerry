// SPDX-License-Identifier: Apache-2.0

#include <pango/pangocairo.h>

#include <algorithm>
#include <memory>

#include "../tab_view_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    namespace {
        void fill(cairo_t* target, std::uint32_t color, double left, double top,
                  double width, double height) noexcept {
            control_detail::x11_detail::set_color(target, color);
            cairo_rectangle(target, left, top, width, height);
            cairo_fill(target);
        }

        void set_font(PangoLayout* layout, const Theme& theme) noexcept {
            char family[4 * (sizeof(theme.font_family) / sizeof(wchar_t)) + 1] =
                {};
            auto* next = family;
            for (const wchar_t letter : theme.font_family) {
                if (!letter ||
                    !g_unichar_validate(static_cast<gunichar>(letter))) {
                    break;
                }
                next += g_unichar_to_utf8(static_cast<gunichar>(letter), next);
            }
            auto* font = pango_font_description_new();
            pango_font_description_set_family(font,
                                              family[0] ? family : "Sans");
            pango_font_description_set_absolute_size(
                font, theme.font_size * PANGO_SCALE);
            pango_layout_set_font_description(layout, font);
            pango_font_description_free(font);
        }
    }  // namespace

    ErrorCode TabView::Impl::paint(Control& control, cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        const auto& state = *static_cast<TabView&>(control).impl_;
        const auto& host = state.host;
        const auto& theme = host.theme;
        const double width = host.size.width;
        const int height = std::min(state.header_height(), host.size.height);
        set_color(target, theme.background);
        cairo_paint(target);
        fill(target, theme.surface, 0, 0, width, height);
        if (state.pages.empty()) {
            return cairo_result(cairo_status(target));
        }

        const std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layout(
            pango_cairo_create_layout(target), g_object_unref);
        if (!layout) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        set_font(layout.get(), theme);
        pango_layout_set_single_paragraph_mode(layout.get(), TRUE);
        pango_layout_set_ellipsize(layout.get(), PANGO_ELLIPSIZE_END);
        pango_layout_set_alignment(layout.get(), PANGO_ALIGN_CENTER);

        const bool enabled = host.accepts_input();
        const bool focused = enabled && host.owner->focused(host);
        const auto accent = enabled ? theme.accent : theme.disabled_text;
        const auto text = enabled ? theme.text : theme.disabled_text;
        const auto tab_width = width / state.pages.size();
        const auto padding = theme.spacing;
        const auto bottom = std::max(0, height - 3);
        const auto usable =
            std::min(tab_width - 2 * padding,
                     static_cast<double>(G_MAXINT / PANGO_SCALE));
        if (usable > 0) {
            pango_layout_set_width(layout.get(),
                                   static_cast<int>(usable * PANGO_SCALE));
        }
        for (std::size_t index = 0; index < state.pages.size(); ++index) {
            const auto left = index * tab_width;
            const bool selected = index == state.current;
            if (index == state.pressed || (selected && focused)) {
                fill(target, theme.selection, left, 0, tab_width, height);
            }
            if (selected) {
                fill(target, accent, left, bottom, tab_width, height - bottom);
            }
            const auto& title = state.pages[index].title;
            if (usable > 0 && bottom > 0 && !title.empty()) {
                pango_layout_set_text(layout.get(), title.data(),
                                      static_cast<int>(title.size()));
                int text_height = 0;
                pango_layout_get_pixel_size(layout.get(), nullptr,
                                            &text_height);
                cairo_save(target);
                cairo_rectangle(target, left, 0, tab_width, bottom);
                cairo_clip(target);
                set_color(target, text);
                cairo_move_to(target, left + padding,
                              std::max(0, bottom - text_height) / 2.0);
                pango_cairo_show_layout(target, layout.get());
                cairo_restore(target);
            }
        }
        if (focused && state.current == NO_SELECTION && width > 1 &&
            height > 1) {
            set_color(target, accent);
            cairo_set_line_width(target, 1);
            cairo_rectangle(target, 0.5, 0.5, width - 1, height - 1);
            cairo_stroke(target);
        }
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
