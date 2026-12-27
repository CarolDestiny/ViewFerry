// SPDX-License-Identifier: Apache-2.0

#include <pango/pangocairo.h>

#include <algorithm>
#include <climits>
#include <memory>

#include "../combo_box_impl.hpp"
#include "x11_cairo/control_paint.hpp"

namespace view_ferry {
    namespace {
        using namespace control_detail::x11_detail;
        constexpr auto OK = ErrorCode::SUCCESS;

        struct Unref {
            void operator()(void* value) const noexcept {
                g_object_unref(value);
            }
        };

        struct Free {
            void operator()(int* value) const noexcept { g_free(value); }
        };

        using Layout = std::unique_ptr<PangoLayout, Unref>;

        int display_index(const std::string& value,
                          std::size_t index) noexcept {
            std::size_t display = index;
            for (std::size_t i = 0; i < index; ++i) {
                if (value[i] == '\0') {
                    display += 2;
                }
            }
            return static_cast<int>(display);
        }

        ErrorCode make_layout(const Theme& theme, const std::string& value,
                              Layout& result) noexcept {
            const auto count = static_cast<std::size_t>(
                std::count(value.begin(), value.end(), '\0'));
            if (value.size() > INT_MAX ||
                count >
                    (static_cast<std::size_t>(INT_MAX) - value.size()) / 2) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            std::string storage;
            const std::string* displayed = &value;
            if (count) {
                // Keep a position for every character in the editable value.
                try {
                    storage.reserve(value.size() + 2 * count);
                    for (const auto byte : value) {
                        if (byte == '\0') {
                            storage.append("\xe2\x90\x80");
                        } else {
                            storage.push_back(byte);
                        }
                    }
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                displayed = &storage;
            }

            auto* fonts = pango_cairo_font_map_get_default();
            const std::unique_ptr<PangoContext, Unref> context(
                fonts ? pango_font_map_create_context(fonts) : nullptr);
            Layout layout(context ? pango_layout_new(context.get()) : nullptr);
            const std::unique_ptr<PangoFontDescription,
                                  decltype(&pango_font_description_free)>
                font(pango_font_description_new(), pango_font_description_free);
            if (!layout || !font) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            char family[4 * 64] = {};
            auto* cursor = family;
            for (const auto* ch = theme.font_family; *ch; ++ch) {
                const auto point = static_cast<gunichar>(*ch);
                if (!g_unichar_validate(point)) {
                    family[0] = 0;
                    break;
                }
                cursor += g_unichar_to_utf8(point, cursor);
            }
            pango_font_description_set_family(font.get(),
                                              family[0] ? family : "Sans");
            pango_font_description_set_absolute_size(
                font.get(), theme.font_size * PANGO_SCALE);
            pango_layout_set_font_description(layout.get(), font.get());
            pango_layout_set_single_paragraph_mode(layout.get(), TRUE);
            pango_layout_set_text(layout.get(), displayed->data(),
                                  static_cast<int>(displayed->size()));
            result.swap(layout);
            return OK;
        }

        double pixels(int value) noexcept {
            return static_cast<double>(value) / PANGO_SCALE;
        }

        PangoRectangle place_caret(PangoLayout* layout, int index, int width,
                                   float& horizontal_offset) noexcept {
            PangoRectangle caret{};
            pango_layout_get_cursor_pos(layout, index, &caret, nullptr);
            const auto x = pixels(caret.x);
            const auto minimum = std::max(0.0, x - width + 1.0);
            horizontal_offset = static_cast<float>(
                std::max(minimum, std::min(x, double(horizontal_offset))));
            return caret;
        }

        void paint_selection(cairo_t* target, PangoLayout* layout, int first,
                             int last, double x, double y, int height,
                             std::uint32_t color) noexcept {
            auto* line = pango_layout_get_line_readonly(layout, 0);
            if (!line) {
                return;
            }
            int* points = nullptr;
            int count = 0;
            pango_layout_line_get_x_ranges(line, first, last, &points, &count);
            const std::unique_ptr<int, Free> ranges(points);
            set_color(target, color);
            for (std::size_t i = 0; i < static_cast<std::size_t>(count); ++i) {
                const auto left = pixels(points[i * 2]);
                const auto right = pixels(points[i * 2 + 1]);
                cairo_rectangle(target, x + left, y, right - left, height);
            }
            cairo_fill(target);
        }
    }  // namespace

    void ComboBox::Impl::set_caret(ControlPosition point,
                                   bool extend) noexcept {
        const auto width = host.size.width - dropdown_width() - text_inset();
        if (width <= 0) {
            return;
        }
        Layout layout;
        if (make_layout(host.theme, edit_text, layout) != OK) {
            return;
        }
        place_caret(layout.get(), display_index(edit_text, caret), width,
                    horizontal_offset);
        auto* line = pango_layout_get_line_readonly(layout.get(), 0);
        if (!line) {
            return;
        }
        int index = 0;
        int trailing = 0;
        const auto x =
            (static_cast<double>(point.x) - text_inset() + horizontal_offset) *
            PANGO_SCALE;
        (void)pango_layout_line_x_to_index(
            line,
            static_cast<int>(
                std::max(static_cast<double>(INT_MIN),
                         std::min(x, static_cast<double>(INT_MAX)))),
            &index, &trailing);
        if (index < 0 || trailing < 0) {
            return;
        }
        const auto* text = pango_layout_get_text(layout.get());
        auto count = g_utf8_pointer_to_offset(text, text + index) + trailing;
        const char* cursor = edit_text.data();
        const char* end = cursor + edit_text.size();
        while (count > 0 && cursor < end) {
            cursor = g_utf8_next_char(cursor);
            --count;
        }
        caret = static_cast<std::size_t>(cursor - edit_text.data());
        if (!extend) {
            anchor = caret;
        }
        ++edit_generation;
        clear_composition();
        refresh();
    }

    ErrorCode ComboBox::Impl::paint(Control& control,
                                    cairo_t* target) noexcept {
        auto& state = *static_cast<ComboBox&>(control).impl_;
        const auto size = state.host.size;
        if (size.width <= 2 || size.height <= 2) {
            return OK;
        }
        const auto& style = state.host.theme;
        const auto enabled = state.host.accepts_input();
        const auto focused = enabled && state.host.owner->focused(state.host);
        auto background = style.disabled;
        if (enabled) {
            background =
                state.pressed || state.popup_open
                    ? style.pressed
                    : (state.host.tracking_mouse ? style.hover : style.surface);
        }
        rounded_rect(target, 1.0, size, style.radius);
        set_color(target, background);
        cairo_fill_preserve(target);
        set_color(target, focused ? style.focus : style.border);
        cairo_set_line_width(target, 1.0);
        cairo_stroke(target);

        const auto arrow = state.dropdown_width();
        const auto middle =
            std::max(size.width - arrow / 2.0, size.width / 2.0);
        const auto center = size.height / 2.0;
        cairo_move_to(target, middle - 4, center - 2);
        cairo_line_to(target, middle, center + 2);
        cairo_line_to(target, middle + 4, center - 2);
        cairo_set_line_width(target, 1.5);
        cairo_stroke(target);

        const auto width = size.width - state.text_inset() - arrow;
        const bool editing = focused && state.editable && !state.popup_open;
        if (width <= 0 || size.height <= 6 ||
            (!editing && state.edit_text.empty())) {
            return cairo_result(cairo_status(target));
        }
        std::string preview;
        const std::string* text = &state.edit_text;
        auto caret = state.caret;
        const auto first = std::min(caret, state.anchor);
        const auto last = std::max(caret, state.anchor);
        if (editing && state.composition_active) {
            try {
                preview = state.edit_text;
                preview.replace(first, last - first, state.composition);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            text = &preview;
            caret = first + state.composition.size();
        }
        Layout layout;
        const auto status = make_layout(style, *text, layout);
        if (status != OK) {
            return status;
        }
        PangoRectangle cursor{};
        if (editing) {
            cursor = place_caret(layout.get(), display_index(*text, caret),
                                 width, state.horizontal_offset);
        } else {
            state.horizontal_offset = 0;
        }
        int height = 0;
        pango_layout_get_pixel_size(layout.get(), nullptr, &height);
        const auto x =
            static_cast<double>(state.text_inset()) - state.horizontal_offset;
        const auto y = 1.0 + std::max(0, size.height - 2 - height) / 2.0;
        cairo_save(target);
        cairo_rectangle(target, state.text_inset(), 1, width, size.height - 2);
        cairo_clip(target);
        if (editing && !state.composition_active && first != last) {
            paint_selection(target, layout.get(), display_index(*text, first),
                            display_index(*text, last), x, y, height,
                            style.selection);
        }
        set_color(target, enabled ? style.text : style.disabled_text);
        cairo_move_to(target, x, y);
        pango_cairo_show_layout(target, layout.get());
        if (editing) {
            set_color(target, style.focus);
            cairo_rectangle(target, x + pixels(cursor.x), y + pixels(cursor.y),
                            1.0, pixels(cursor.height));
            cairo_fill(target);
        }
        cairo_restore(target);
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
