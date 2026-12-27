// SPDX-License-Identifier: Apache-2.0

#include "control_paint.hpp"

#include <pango/pangocairo.h>

#include <algorithm>
#include <climits>
#include <memory>

#include "../control_backend.hpp"

namespace view_ferry {
    namespace control_detail {
        namespace x11_detail {
            namespace {
                struct Unref {
                    void operator()(void* object) const noexcept {
                        g_object_unref(object);
                    }
                };

                void configure_layout(PangoLayout* layout,
                                      const std::string& text,
                                      const Theme& theme, float font_size,
                                      int width) noexcept {
                    char family[4 * 64] = {};
                    char* cursor = family;
                    for (const auto* ch = theme.font_family; *ch; ++ch) {
                        const auto value = static_cast<gunichar>(*ch);
                        if (!g_unichar_validate(value)) {
                            family[0] = 0;
                            break;
                        }
                        cursor += g_unichar_to_utf8(value, cursor);
                    }
                    auto* font = pango_font_description_new();
                    pango_font_description_set_family(
                        font, family[0] ? family : "Sans");
                    pango_font_description_set_absolute_size(
                        font, font_size * PANGO_SCALE);
                    pango_layout_set_font_description(layout, font);
                    pango_font_description_free(font);
                    pango_layout_set_width(
                        layout,
                        std::min(width, INT_MAX / PANGO_SCALE) * PANGO_SCALE);
                    pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
                    pango_layout_set_text(layout, text.data(),
                                          static_cast<int>(text.size()));
                }
            }  // namespace

            ErrorCode cairo_result(cairo_status_t status) noexcept {
                if (status == CAIRO_STATUS_SUCCESS) {
                    return ErrorCode::SUCCESS;
                }
                return status == CAIRO_STATUS_NO_MEMORY
                           ? ErrorCode::OUT_OF_MEMORY
                           : ErrorCode::WINDOW_OPERATION_FAILED;
            }

            void set_color(cairo_t* target, std::uint32_t rgb) noexcept {
                constexpr double MAX_CHANNEL = 255.0;
                cairo_set_source_rgb(target, ((rgb >> 16) & 255) / MAX_CHANNEL,
                                     ((rgb >> 8) & 255) / MAX_CHANNEL,
                                     (rgb & 255) / MAX_CHANNEL);
            }

            void rounded_rect(cairo_t* target, double inset, ControlSize size,
                              double radius) noexcept {
                const auto right = size.width - inset;
                const auto bottom = size.height - inset;
                radius = std::min(
                    radius, std::min(right - inset, bottom - inset) / 2.0);
                cairo_new_path(target);
                if (radius <= 0) {
                    cairo_rectangle(target, inset, inset, right - inset,
                                    bottom - inset);
                    return;
                }
                constexpr double PI = 3.14159265358979323846;
                cairo_arc(target, right - radius, inset + radius, radius,
                          -PI / 2, 0);
                cairo_arc(target, right - radius, bottom - radius, radius, 0,
                          PI / 2);
                cairo_arc(target, inset + radius, bottom - radius, radius,
                          PI / 2, PI);
                cairo_arc(target, inset + radius, inset + radius, radius, PI,
                          3 * PI / 2);
                cairo_close_path(target);
            }

            ErrorCode paint_bgra(cairo_t* target, const std::uint8_t* pixels,
                                 Size source,
                                 ControlSize destination) noexcept {
                // Cairo interprets ARGB32 in native byte order. The caller
                // owns a tightly packed, premultiplied BGRA8 buffer.
                if (!pixels || source.width <= 0 || source.height <= 0 ||
                    source.width > INT_MAX / 4) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                if (destination.width <= 0 || destination.height <= 0) {
                    return ErrorCode::SUCCESS;
                }
#if G_BYTE_ORDER == G_LITTLE_ENDIAN
                // Cairo only reads this surface while painting it.
                auto* surface = cairo_image_surface_create_for_data(
                    const_cast<unsigned char*>(pixels), CAIRO_FORMAT_ARGB32,
                    source.width, source.height, source.width * 4);
#else
                auto* surface = cairo_image_surface_create(
                    CAIRO_FORMAT_ARGB32, source.width, source.height);
                if (cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS) {
                    auto* data = cairo_image_surface_get_data(surface);
                    const int stride = cairo_image_surface_get_stride(surface);
                    for (int y = 0; y < source.height; ++y) {
                        auto* row =
                            reinterpret_cast<std::uint32_t*>(data + y * stride);
                        for (int x = 0; x < source.width; ++x, pixels += 4) {
                            row[x] =
                                static_cast<std::uint32_t>(pixels[3]) << 24 |
                                static_cast<std::uint32_t>(pixels[2]) << 16 |
                                static_cast<std::uint32_t>(pixels[1]) << 8 |
                                pixels[0];
                        }
                    }
                    cairo_surface_mark_dirty(surface);
                }
#endif
                const auto result = cairo_result(cairo_surface_status(surface));
                if (result == ErrorCode::SUCCESS) {
                    cairo_save(target);
                    cairo_rectangle(target, 0, 0, destination.width,
                                    destination.height);
                    cairo_clip(target);
                    if (source.width != destination.width ||
                        source.height != destination.height) {
                        cairo_scale(target,
                                    static_cast<double>(destination.width) /
                                        source.width,
                                    static_cast<double>(destination.height) /
                                        source.height);
                    }
                    cairo_set_source_surface(target, surface, 0, 0);
                    cairo_pattern_set_extend(cairo_get_source(target),
                                             CAIRO_EXTEND_PAD);
                    cairo_pattern_set_filter(cairo_get_source(target),
                                             CAIRO_FILTER_BILINEAR);
                    cairo_paint(target);
                    cairo_restore(target);
                }
                cairo_surface_destroy(surface);
                return result == ErrorCode::SUCCESS
                           ? cairo_result(cairo_status(target))
                           : result;
            }

            ErrorCode draw_text(cairo_t* target, const std::string& text,
                                const Theme& theme, float font_size,
                                Rect bounds, std::uint32_t color,
                                bool centered) noexcept {
                if (text.empty() || bounds.width <= 0 || bounds.height <= 0) {
                    return ErrorCode::SUCCESS;
                }
                if (text.size() > INT_MAX) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                const std::unique_ptr<PangoLayout, Unref> layout(
                    pango_cairo_create_layout(target));
                if (!layout) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                configure_layout(layout.get(), text, theme, font_size,
                                 bounds.width);
                if (centered) {
                    pango_layout_set_alignment(layout.get(),
                                               PANGO_ALIGN_CENTER);
                }
                int height = 0;
                pango_layout_get_pixel_size(layout.get(), nullptr, &height);
                cairo_save(target);
                cairo_rectangle(target, bounds.x, bounds.y, bounds.width,
                                bounds.height);
                cairo_clip(target);
                set_color(target, color);
                cairo_move_to(
                    target, bounds.x,
                    bounds.y + std::max(0, bounds.height - height) / 2.0);
                pango_cairo_show_layout(target, layout.get());
                cairo_restore(target);
                return cairo_result(cairo_status(target));
            }

            ErrorCode measure_text(const std::string& text, const Theme& theme,
                                   float font_size, int inner, int dx, int dy,
                                   int limit, ControlSize& result) noexcept {
                const std::unique_ptr<PangoContext, Unref> context(
                    pango_font_map_create_context(
                        pango_cairo_font_map_get_default()));
                if (!context) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                const std::unique_ptr<PangoLayout, Unref> layout(
                    pango_layout_new(context.get()));
                if (!layout) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                configure_layout(layout.get(), text, theme, font_size, inner);
                int width = 0;
                int height = 0;
                pango_layout_get_pixel_size(layout.get(), &width, &height);
                result = {std::min(limit, std::max(width, 1) + dx),
                          std::max(height, 1) + dy};
                return ErrorCode::SUCCESS;
            }
        }  // namespace x11_detail

        ErrorCode Backend::paint(cairo_t* target) noexcept {
            if (!owner || !ready || destroying || !visible) {
                return ErrorCode::INVALID_STATE;
            }
            using namespace x11_detail;
            Host::Activity guard(*owner);
            ErrorCode result = ErrorCode::SUCCESS;
            if (native_paint) {
                result = native_paint(control, target);
                if (result == ErrorCode::SUCCESS && has_error &&
                    size.width > 2 && size.height > 2) {
                    rounded_rect(target, 1, size, theme.radius);
                    set_color(target, theme.error);
                    cairo_set_line_width(target, 2);
                    cairo_stroke(target);
                }
            } else {
                const auto frame_size = size;
                DrawingSurface frame;
                result = frame.reset(
                    {frame_size.width, frame_size.height},
                    {static_cast<std::uint8_t>(theme.background >> 16),
                     static_cast<std::uint8_t>(theme.background >> 8),
                     static_cast<std::uint8_t>(theme.background), 255});
                if (result == ErrorCode::SUCCESS) {
                    control.on_draw({{0, 0}, frame_size, frame.context()});
                    result = paint_bgra(target, frame.pixels(),
                                        {frame_size.width, frame_size.height},
                                        frame_size);
                }
            }
            if (result == ErrorCode::SUCCESS) {
                result = cairo_result(cairo_status(target));
            }
            if (result != ErrorCode::SUCCESS) {
                control.on_draw_error(result);
            }
            return result;
        }
    }  // namespace control_detail
}  // namespace view_ferry
