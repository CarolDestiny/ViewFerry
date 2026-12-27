// SPDX-License-Identifier: Apache-2.0

#include <pango/pangocairo.h>

#include <algorithm>
#include <memory>

#include "../menu_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    namespace {
        void configure_text(PangoLayout* layout, const Theme& theme) noexcept {
            char family[4 * (sizeof(theme.font_family) / sizeof(wchar_t)) + 1] =
                {};
            auto* cursor = family;
            for (const auto letter : theme.font_family) {
                const auto code_point = static_cast<gunichar>(letter);
                if (!code_point || !g_unichar_validate(code_point)) {
                    break;
                }
                cursor += g_unichar_to_utf8(code_point, cursor);
            }
            auto* description = pango_font_description_new();
            pango_font_description_set_family(description,
                                              family[0] ? family : "Sans");
            pango_font_description_set_absolute_size(
                description, theme.font_size * PANGO_SCALE);
            pango_layout_set_font_description(layout, description);
            pango_font_description_free(description);
            pango_layout_set_single_paragraph_mode(layout, TRUE);
            pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        }
    }  // namespace

    ErrorCode Menu::Impl::paint(Control& control, cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        const auto& state = *static_cast<Menu&>(control).impl_;
        const auto& host = state.host;
        const auto& theme = host.theme;
        set_color(target, theme.surface);
        cairo_paint(target);
        const auto width = host.size.width;
        const auto height = host.size.height;
        if (width <= 4 || height <= 0 || state.values.empty()) {
            return cairo_result(cairo_status(target));
        }
        const std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layout(
            pango_cairo_create_layout(target), g_object_unref);
        if (!layout) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        configure_text(layout.get(), theme);
        const auto row_height = state.row_height();
        const auto shown =
            std::min(state.values.size(),
                     static_cast<std::size_t>((height - 1) / row_height + 1));
        const bool enabled = host.accepts_input();
        const bool focused = enabled && state.focused();
        const auto inset = static_cast<double>(theme.spacing);
        for (std::size_t index = 0; index < shown; ++index) {
            const auto& item = state.values[index];
            const auto top = static_cast<int>(index) * row_height;
            const auto middle = top + row_height / 2.0;
            if (item.kind == MenuItemKind::SEPARATOR) {
                if (width > 8) {
                    set_color(target, theme.border);
                    cairo_rectangle(target, 4, static_cast<int>(middle),
                                    width - 8, 1);
                    cairo_fill(target);
                }
                continue;
            }
            cairo_save(target);
            cairo_translate(target, 0, top);
            rounded_rect(target, 2.0, {width, row_height}, theme.radius);
            if (focused && item.enabled && state.cursor == index) {
                set_color(target,
                          state.pressed == index ? theme.pressed : theme.hover);
                cairo_fill_preserve(target);
            }
            set_color(target, theme.border);
            cairo_set_line_width(target, 1);
            cairo_stroke(target);
            cairo_restore(target);

            const auto text_x = item.checked ? inset + 14 : inset;
            const auto room = static_cast<double>(width) - inset - text_x;
            set_color(target, enabled && item.enabled ? theme.text
                                                      : theme.disabled_text);
            if (item.checked && inset + 10 < width) {
                cairo_set_line_width(target, 1.5);
                cairo_move_to(target, inset, middle);
                cairo_line_to(target, inset + 3, middle + 3);
                cairo_line_to(target, inset + 9, middle - 4);
                cairo_stroke(target);
            }
            const auto length =
                std::min(item.text.size(), item.text.find('\0'));
            if (room > 0 && length > 0 && length <= G_MAXINT) {
                const auto available =
                    std::min(room, static_cast<double>(G_MAXINT / PANGO_SCALE));
                pango_layout_set_width(
                    layout.get(), static_cast<int>(available * PANGO_SCALE));
                pango_layout_set_text(layout.get(), item.text.data(),
                                      static_cast<int>(length));
                int text_height = 0;
                pango_layout_get_pixel_size(layout.get(), nullptr,
                                            &text_height);
                cairo_save(target);
                cairo_rectangle(target, text_x, top + 2, room, row_height - 4);
                cairo_clip(target);
                cairo_move_to(target, text_x, middle - text_height / 2.0);
                pango_cairo_show_layout(target, layout.get());
                cairo_restore(target);
            }
        }
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
