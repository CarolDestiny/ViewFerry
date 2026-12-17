// SPDX-License-Identifier: Apache-2.0

#include <cstdlib>

#include "raster.hpp"

namespace view_ferry {
    namespace {
        // Double the coordinates to test pixel centers without floating point.
        // With extents <= 2^14 the ellipse sum fits in 57 bits plus sign.
        bool contains(Rect r, int radius, bool ellipse, int x, int y) noexcept {
            const int dx = std::abs(2 * (x - r.x) + 1 - r.width);
            const int dy = std::abs(2 * (y - r.y) + 1 - r.height);
            if (dx >= r.width || dy >= r.height) {
                return false;
            }
            if (ellipse) {
                const std::int64_t w = r.width;
                const std::int64_t h = r.height;
                return w * w * dy * dy + h * h * dx * dx <= w * w * h * h;
            }
            const int u = std::max(0, dx - r.width + 2 * radius);
            const int v = std::max(0, dy - r.height + 2 * radius);
            return u * u + v * v <= 4 * radius * radius;
        }
    }  // namespace

    ErrorCode DrawingContext::shape(Rect rect, int radius, bool ellipse,
                                    int stroke, Color color) noexcept {
        if (!pixels_) {
            return ErrorCode::INVALID_STATE;
        }
        if (!raster::valid(rect) || radius < 0 ||
            radius > std::min(rect.width, rect.height) / 2 || stroke < 0 ||
            stroke > MAX_DRAWING_EXTENT || stroke > rect.width / 2 ||
            stroke > rect.height / 2) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto area = raster::intersect(rect, clip_);
        const Rect inner = {rect.x + stroke, rect.y + stroke,
                            rect.width - 2 * stroke, rect.height - 2 * stroke};
        const int inner_radius = std::max(0, radius - stroke);
        for (int y = area.y; y < area.y + area.height; ++y) {
            for (int x = area.x; x < area.x + area.width; ++x) {
                if (contains(rect, radius, ellipse, x, y) &&
                    (!stroke ||
                     !contains(inner, inner_radius, ellipse, x, y))) {
                    blend(x, y, color);
                }
            }
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode DrawingContext::fill_rect(Rect r, Color c) noexcept {
        return shape(r, 0, false, 0, c);
    }

    ErrorCode DrawingContext::draw_rect(Rect r, Color c, int width) noexcept {
        return draw_rounded_rect(r, 0, c, width);
    }

    ErrorCode DrawingContext::fill_rounded_rect(Rect r, int radius,
                                                Color c) noexcept {
        return shape(r, radius, false, 0, c);
    }

    ErrorCode DrawingContext::draw_rounded_rect(Rect r, int radius, Color c,
                                                int width) noexcept {
        return width > 0 ? shape(r, radius, false, width, c)
                         : ErrorCode::INVALID_ARGUMENT;
    }

    ErrorCode DrawingContext::fill_ellipse(Rect r, Color c) noexcept {
        return shape(r, 0, true, 0, c);
    }

    ErrorCode DrawingContext::draw_ellipse(Rect r, Color c,
                                           int width) noexcept {
        return width > 0 ? shape(r, 0, true, width, c)
                         : ErrorCode::INVALID_ARGUMENT;
    }

    ErrorCode DrawingContext::draw_line(Point a, Point b, Color c) noexcept {
        if (!pixels_) {
            return ErrorCode::INVALID_STATE;
        }
        if (!raster::valid(a) || !raster::valid(b)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        // Canonical endpoint order fixes the tie rule for reversed lines.
        if (a.x > b.x || (a.x == b.x && a.y > b.y)) {
            std::swap(a, b);
        }
        const int dx = std::abs(b.x - a.x);
        const int sx = a.x < b.x ? 1 : -1;
        const int dy = -std::abs(b.y - a.y);
        const int sy = a.y < b.y ? 1 : -1;
        int error = dx + dy;
        for (;;) {
            if (a.x >= clip_.x && a.x < clip_.x + clip_.width &&
                a.y >= clip_.y && a.y < clip_.y + clip_.height) {
                blend(a.x, a.y, c);
            }
            if (a.x == b.x && a.y == b.y) {
                return ErrorCode::SUCCESS;
            }
            const int twice = 2 * error;
            if (twice >= dy) {
                error += dy;
                a.x += sx;
            }
            if (twice <= dx) {
                error += dx;
                a.y += sy;
            }
        }
    }
}  // namespace view_ferry
