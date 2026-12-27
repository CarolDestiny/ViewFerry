// SPDX-License-Identifier: Apache-2.0

#include <pango/pangocairo.h>

#include <algorithm>
#include <climits>
#include <memory>

#include "../list_view_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    namespace {
        struct UnrefLayout {
            void operator()(PangoLayout* layout) const noexcept {
                g_object_unref(layout);
            }
        };

        using Layout = std::unique_ptr<PangoLayout, UnrefLayout>;

        ErrorCode prepare_layout(cairo_t* target, const Theme& theme, int width,
                                 Layout& layout) noexcept {
            layout.reset(pango_cairo_create_layout(target));
            auto* font = pango_font_description_new();
            if (!layout || !font) {
                if (font) {
                    pango_font_description_free(font);
                }
                return ErrorCode::OUT_OF_MEMORY;
            }

            char family[4 * 64] = {};
            auto* out = family;
            for (const auto* ch = theme.font_family; *ch; ++ch) {
                const auto value = static_cast<gunichar>(*ch);
                if (!g_unichar_validate(value)) {
                    family[0] = 0;
                    break;
                }
                out += g_unichar_to_utf8(value, out);
            }
            pango_font_description_set_family(font,
                                              family[0] ? family : "Sans");
            pango_font_description_set_absolute_size(
                font, theme.font_size * PANGO_SCALE);
            pango_layout_set_font_description(layout.get(), font);
            pango_font_description_free(font);
            pango_layout_set_single_paragraph_mode(layout.get(), TRUE);
            pango_layout_set_width(
                layout.get(),
                std::min(width, INT_MAX / PANGO_SCALE) * PANGO_SCALE);
            pango_layout_set_ellipsize(layout.get(), PANGO_ELLIPSIZE_END);
            return ErrorCode::SUCCESS;
        }
    }  // namespace

    ErrorCode ListView::Impl::paint(Control& control,
                                    cairo_t* target) noexcept {
        using namespace control_detail::x11_detail;
        auto& state = *static_cast<ListView&>(control).impl_;
        const auto size = state.host.size;
        if (size.width <= 0 || size.height <= 0) {
            return ErrorCode::SUCCESS;
        }

        const auto& theme = state.host.theme;
        const int height = state.row_height();
        const int pad = theme.spacing;
        const int text_width = size.width - 2 * pad;
        const bool enabled = state.host.accepts_input();
        const bool focused = enabled && state.host.owner->focused(state.host);
        set_color(target, theme.background);
        cairo_paint(target);
        state.clamp_first_row(size.height);
        const auto visible =
            static_cast<std::size_t>((size.height - 1) / height + 1);
        const auto rows =
            std::min(visible, state.items.size() - state.first_visible);
        Layout layout;
        for (std::size_t row = 0; row < rows; ++row) {
            const auto index = state.first_visible + row;
            const auto& item = state.items[index];
            const double top = static_cast<double>(row) * height;
            const bool selected = index == state.current;
            cairo_rectangle(target, 0, top, size.width, height);
            set_color(target, selected ? theme.selection : theme.surface);
            cairo_fill(target);
            if (selected && focused && size.width > 2) {
                cairo_rectangle(target, 0.5, top + 0.5, size.width - 1,
                                height - 1);
                cairo_set_line_width(target, 1.0);
                set_color(target, theme.focus);
                cairo_stroke(target);
            }
            if (item.text.empty() || text_width <= 0) {
                continue;
            }
            if (item.text.size() > INT_MAX) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            if (!layout) {
                const auto status =
                    prepare_layout(target, theme, text_width, layout);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
            }
            pango_layout_set_text(layout.get(), item.text.data(),
                                  static_cast<int>(item.text.size()));
            int width = 0, text_height = 0;
            pango_layout_get_pixel_size(layout.get(), &width, &text_height);

            cairo_save(target);
            cairo_rectangle(target, pad, top + 2, text_width, height - 4);
            cairo_clip(target);
            set_color(target, enabled && item.enabled ? theme.text
                                                      : theme.disabled_text);
            cairo_move_to(target, pad,
                          top + std::max(0, height - text_height) / 2.0);
            pango_cairo_show_layout(target, layout.get());
            cairo_restore(target);
        }
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
