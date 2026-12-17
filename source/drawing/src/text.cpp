// SPDX-License-Identifier: Apache-2.0

#include "raster.hpp"

namespace view_ferry {
    ErrorCode DrawingContext::measure_text(const std::u32string& text,
                                           const BitmapFont& font,
                                           Size& result) const noexcept {
        if (!raster::valid(font.cell) || !font.masks || !font.bytes ||
            font.first > 0x10ffff ||
            (font.first >= 0xd800 && font.first <= 0xdfff) ||
            text.size() > static_cast<std::size_t>(MAX_DRAWING_EXTENT /
                                                   font.cell.width)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const std::size_t stride = font.cell.width * font.cell.height;
        const auto count = font.bytes / stride;
        if (font.bytes % stride || !count || count > 0x110000u - font.first ||
            (font.first < 0xd800 && font.first + count > 0xd800)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        // Validate the entire run before drawing the first glyph.
        for (char32_t ch : text) {
            if (ch < font.first || ch - font.first >= count ||
                (ch >= 0xd800 && ch <= 0xdfff)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
        }
        result = {static_cast<int>(text.size()) * font.cell.width,
                  font.cell.height};
        return ErrorCode::SUCCESS;
    }

    ErrorCode DrawingContext::draw_text(Point origin,
                                        const std::u32string& text,
                                        const BitmapFont& font,
                                        Color color) noexcept {
        if (!pixels_) {
            return ErrorCode::INVALID_STATE;
        }
        Size size = {};
        if (!raster::valid(origin) ||
            measure_text(text, font, size) != ErrorCode::SUCCESS) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto area = raster::intersect(
            {origin.x, origin.y, size.width, size.height}, clip_);
        const std::size_t stride = font.cell.width * font.cell.height;
        for (int y = area.y; y < area.y + area.height; ++y) {
            for (int x = area.x; x < area.x + area.width; ++x) {
                const int offset = x - origin.x;
                const auto ch = text[offset / font.cell.width];
                const auto index = (ch - font.first) * stride +
                                   (y - origin.y) * font.cell.width +
                                   offset % font.cell.width;
                Color pixel = color;
                pixel.a = raster::scale(color.a, font.masks[index]);
                blend(x, y, pixel);
            }
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
