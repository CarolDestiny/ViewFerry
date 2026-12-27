// SPDX-License-Identifier: Apache-2.0

#include <pango/pangocairo.h>

#include <algorithm>
#include <climits>
#include <memory>

#include "../text_edit_impl.hpp"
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

        std::size_t code_point_count(const char* bytes,
                                     std::size_t length) noexcept {
            std::size_t count = 0;
            for (std::size_t i = 0; i < length; ++i) {
                if ((static_cast<unsigned char>(bytes[i]) & 0xc0u) != 0x80u) {
                    ++count;
                }
            }
            return count;
        }

        int byte_index(const std::string& text, std::size_t point) noexcept {
            std::size_t offset = 0;
            while (offset < text.size() && point) {
                ++offset;
                while (offset < text.size() &&
                       (static_cast<unsigned char>(text[offset]) & 0xc0u) ==
                           0x80u) {
                    ++offset;
                }
                --point;
            }
            return static_cast<int>(offset);
        }

        ErrorCode display_text(const std::string& value,
                               const std::string*& result,
                               std::string& storage) noexcept {
            result = &value;
            if (value.size() > INT_MAX) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto count = static_cast<std::size_t>(
                std::count(value.begin(), value.end(), '\0'));
            if (!count) {
                return OK;
            }
            if (count >
                (static_cast<std::size_t>(INT_MAX) - value.size()) / 2) {
                return ErrorCode::INVALID_ARGUMENT;
            }

            // Pango stops at the first NUL, even with an explicit length.
            // A visible symbol preserves every logical code point's index.
            try {
                std::string converted;
                converted.reserve(value.size() + 2 * count);
                for (const auto byte : value) {
                    if (byte == '\0') {
                        converted.append("\xe2\x90\x80");
                    } else {
                        converted.push_back(byte);
                    }
                }
                storage.swap(converted);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            result = &storage;
            return OK;
        }

        ErrorCode make_layout(const Theme& theme, const std::string& value,
                              Layout& result) noexcept {
            auto* fonts = pango_cairo_font_map_get_default();
            if (!fonts) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            const std::unique_ptr<PangoContext, Unref> context(
                pango_font_map_create_context(fonts));
            if (!context) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            Layout layout(pango_layout_new(context.get()));
            if (!layout) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            char family[4 * 64] = {};
            auto* cursor = family;
            for (const auto* ch = theme.font_family; *ch; ++ch) {
                const auto code_point = static_cast<gunichar>(*ch);
                if (!g_unichar_validate(code_point)) {
                    family[0] = 0;
                    break;
                }
                cursor += g_unichar_to_utf8(code_point, cursor);
            }
            const std::unique_ptr<PangoFontDescription,
                                  decltype(&pango_font_description_free)>
                font(pango_font_description_new(), pango_font_description_free);
            if (!font) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            pango_font_description_set_family(font.get(),
                                              family[0] ? family : "Sans");
            pango_font_description_set_absolute_size(
                font.get(), theme.font_size * PANGO_SCALE);
            pango_layout_set_font_description(layout.get(), font.get());
            pango_layout_set_single_paragraph_mode(layout.get(), TRUE);
            pango_layout_set_text(layout.get(), value.data(),
                                  static_cast<int>(value.size()));
            result.swap(layout);
            return OK;
        }

        double pixels(int units) noexcept {
            return static_cast<double>(units) / PANGO_SCALE;
        }

        PangoRectangle place_caret(PangoLayout* layout, int index,
                                   double viewport_width,
                                   float& horizontal_offset) noexcept {
            PangoRectangle cursor{};
            pango_layout_get_cursor_pos(layout, index, &cursor, nullptr);
            int width = 0;
            pango_layout_get_size(layout, &width, nullptr);
            const double caret_x = pixels(cursor.x);
            const double max_offset =
                std::max(0.0, pixels(width) + 1.0 - viewport_width);
            double scroll = horizontal_offset;
            if (caret_x < scroll) {
                scroll = caret_x;
            } else if (caret_x > scroll + viewport_width - 1.0) {
                scroll = caret_x + 1.0 - viewport_width;
            }
            horizontal_offset =
                static_cast<float>(std::max(0.0, std::min(max_offset, scroll)));
            return cursor;
        }

        void draw_selection(PangoLayout* layout, cairo_t* target, int begin,
                            int end, double x, double y, double height,
                            std::uint32_t color) noexcept {
            auto* line = pango_layout_get_line_readonly(layout, 0);
            if (!line) {
                return;
            }
            int* points = nullptr;
            int count = 0;
            pango_layout_line_get_x_ranges(line, begin, end, &points, &count);
            const std::unique_ptr<int, Free> ranges(points);
            set_color(target, color);
            for (std::size_t i = 0; i < static_cast<std::size_t>(count); ++i) {
                const auto left = pixels(points[2 * i]);
                const auto right = pixels(points[2 * i + 1]);
                cairo_rectangle(target, x + left, y, right - left, height);
            }
            cairo_fill(target);
        }
    }  // namespace

    bool TextEdit::Impl::point_to_code_point(Impl& state, ControlPosition point,
                                             std::size_t& result) noexcept {
        const auto viewport_width =
            state.host.size.width - 2 * state.horizontal_inset();
        if (viewport_width <= 0) {
            return false;
        }
        std::string storage;
        const std::string* presented = nullptr;
        Layout layout;
        if (display_text(state.value, presented, storage) != OK ||
            make_layout(state.host.theme, *presented, layout) != OK) {
            return false;
        }
        const auto caret = state.selection_reversed ? state.selection_start
                                                    : state.selection_end;
        place_caret(layout.get(), byte_index(*presented, caret), viewport_width,
                    state.horizontal_offset);
        const auto x = (static_cast<double>(point.x) -
                        state.horizontal_inset() + state.horizontal_offset) *
                       PANGO_SCALE;
        auto* line = pango_layout_get_line_readonly(layout.get(), 0);
        if (!line) {
            return false;
        }
        int byte = 0;
        int trailing = 0;
        (void)pango_layout_line_x_to_index(
            line,
            static_cast<int>(
                std::max(static_cast<double>(INT_MIN),
                         std::min(x, static_cast<double>(INT_MAX)))),
            &byte, &trailing);
        if (byte < 0 || trailing < 0 ||
            static_cast<std::size_t>(byte) > presented->size()) {
            return false;
        }
        const auto count =
            code_point_count(presented->data(), static_cast<std::size_t>(byte));
        result = std::min(state.text_length(),
                          count + static_cast<std::size_t>(trailing));
        return true;
    }

    ErrorCode TextEdit::Impl::paint(Control& control,
                                    cairo_t* target) noexcept {
        auto& state = *static_cast<TextEdit&>(control).impl_;
        const auto size = state.host.size;
        if (size.width <= 2 || size.height <= 2) {
            return OK;
        }
        const auto& theme = state.host.theme;
        const auto enabled = state.host.accepts_input();
        const auto focused = enabled && state.host.owner->focused(state.host);

        rounded_rect(target, 1.0, size, theme.radius);
        set_color(target, enabled ? theme.surface : theme.disabled);
        cairo_fill_preserve(target);
        set_color(target, focused || (enabled && state.host.tracking_mouse)
                              ? theme.focus
                              : theme.border);
        cairo_set_line_width(target, focused ? 1.5 : 1.0);
        cairo_stroke(target);

        const auto inset = state.horizontal_inset();
        const auto width = size.width - 2 * inset;
        const auto height = size.height - 2 * VERTICAL_INSET;
        if (width <= 0 || height <= 0) {
            return cairo_result(cairo_status(target));
        }

        std::string storage;
        const std::string* raw = &state.value;
        auto caret = state.selection_reversed ? state.selection_start
                                              : state.selection_end;
        if (state.composition_active) {
            try {
                const auto start =
                    state.value_byte_offset(state.selection_start);
                const auto end = state.value_byte_offset(state.selection_end);
                storage.append(state.value, 0, start);
                storage.append(state.composition);
                storage.append(state.value, end, std::string::npos);
                raw = &storage;
                caret = state.selection_start +
                        code_point_count(state.composition.data(),
                                         state.composition.size());
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        const std::string* displayed = nullptr;
        const auto converted = display_text(*raw, displayed, storage);
        if (converted != OK) {
            return converted;
        }
        Layout layout;
        const auto prepared = make_layout(theme, *displayed, layout);
        if (prepared != OK) {
            return prepared;
        }
        const auto cursor =
            place_caret(layout.get(), byte_index(*displayed, caret), width,
                        state.horizontal_offset);
        int measured_height = 0;
        pango_layout_get_pixel_size(layout.get(), nullptr, &measured_height);
        const auto x = static_cast<double>(inset) - state.horizontal_offset;
        const auto y =
            VERTICAL_INSET + std::max(0, height - measured_height) / 2.0;

        cairo_save(target);
        cairo_rectangle(target, inset, VERTICAL_INSET, width, height);
        cairo_clip(target);
        if (focused && !state.composition_active &&
            state.selection_start != state.selection_end) {
            draw_selection(layout.get(), target,
                           byte_index(*displayed, state.selection_start),
                           byte_index(*displayed, state.selection_end), x, y,
                           measured_height, theme.selection);
        }

        set_color(target, enabled ? theme.text : theme.disabled_text);
        cairo_move_to(target, x, y);
        pango_cairo_show_layout(target, layout.get());
        if (focused) {
            set_color(target, theme.focus);
            cairo_rectangle(target, x + pixels(cursor.x), y + pixels(cursor.y),
                            1.0, pixels(cursor.height));
            cairo_fill(target);
        }
        cairo_restore(target);
        return cairo_result(cairo_status(target));
    }
}  // namespace view_ferry
