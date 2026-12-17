// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_DRAWING_HPP_
#define VIEW_FERRY_DRAWING_HPP_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <view_ferry/error.hpp>

namespace view_ferry {
    struct Point;
    struct Size;
    struct Rect;
    struct Color;
    struct BitmapFont;
    class DrawingContext;
    class DrawingSurface;
    constexpr int MAX_DRAWING_EXTENT = 16384;
    constexpr int MAX_DRAWING_PIXELS = 16777216;
}  // namespace view_ferry

struct view_ferry::Point {
    int x;
    int y;
};

struct view_ferry::Size {
    int width;
    int height;
};

struct view_ferry::Rect {
    int x;
    int y;
    int width;
    int height;
};

struct view_ferry::Color {
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;
    std::uint8_t a;
};

// Borrowed, tightly packed 8-bit coverage masks in code point order.
struct view_ferry::BitmapFont {
    Size cell;
    char32_t first;
    const std::uint8_t* masks;
    std::size_t bytes;
};

class view_ferry::DrawingContext {
public:
    DrawingContext(const DrawingContext&) = delete;
    DrawingContext& operator=(const DrawingContext&) = delete;

    Rect bounds() const noexcept;
    ErrorCode set_clip(Rect rect) noexcept;
    ErrorCode draw_line(Point start, Point end, Color color) noexcept;
    ErrorCode fill_rect(Rect rect, Color color) noexcept;
    ErrorCode draw_rect(Rect rect, Color color, int width = 1) noexcept;
    ErrorCode fill_rounded_rect(Rect rect, int radius, Color color) noexcept;
    ErrorCode draw_rounded_rect(Rect rect, int radius, Color color,
                                int width = 1) noexcept;
    ErrorCode fill_ellipse(Rect rect, Color color) noexcept;
    ErrorCode draw_ellipse(Rect rect, Color color, int width = 1) noexcept;
    ErrorCode measure_text(const std::u32string& text, const BitmapFont& font,
                           Size& result) const noexcept;
    ErrorCode draw_text(Point origin, const std::u32string& text,
                        const BitmapFont& font, Color color) noexcept;

private:
    friend class DrawingSurface;
    DrawingContext() noexcept = default;
    ~DrawingContext() noexcept = default;
    void blend(int x, int y, Color color) noexcept;
    ErrorCode shape(Rect rect, int radius, bool ellipse, int stroke,
                    Color color) noexcept;
    std::uint8_t* pixels_ = nullptr;
    Rect bounds_ = {};
    Rect clip_ = {};
};

class view_ferry::DrawingSurface {
public:
    DrawingSurface() noexcept = default;
    DrawingSurface(const DrawingSurface&) = delete;
    DrawingSurface& operator=(const DrawingSurface&) = delete;

    // Reuse allocations when possible; reset invalidates the previous frame.
    ErrorCode reset(Size size, Color background) noexcept;
    DrawingContext& context() noexcept { return context_; }
    // Top-down, premultiplied BGRA8. Invalidated by reset or destruction.
    const std::uint8_t* pixels() const noexcept { return storage_.get(); }

private:
    std::unique_ptr<std::uint8_t[]> storage_;
    DrawingContext context_;
};

#endif  // VIEW_FERRY_DRAWING_HPP_
