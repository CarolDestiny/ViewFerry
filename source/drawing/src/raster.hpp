// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_RASTER_HPP_
#define VIEW_FERRY_RASTER_HPP_

#include <algorithm>
#include <view_ferry/drawing.hpp>

namespace view_ferry {
    namespace raster {
        static_assert(sizeof(int) >= 4, "Drawing requires 32-bit integers");

        inline bool valid(Point p) noexcept {
            return p.x >= -MAX_DRAWING_EXTENT && p.x <= MAX_DRAWING_EXTENT &&
                   p.y >= -MAX_DRAWING_EXTENT && p.y <= MAX_DRAWING_EXTENT;
        }

        inline bool valid(Size size) noexcept {
            return size.width > 0 && size.width <= MAX_DRAWING_EXTENT &&
                   size.height > 0 && size.height <= MAX_DRAWING_EXTENT;
        }

        inline bool valid(Rect r) noexcept {
            return valid(Point{r.x, r.y}) && valid(Size{r.width, r.height}) &&
                   r.x <= MAX_DRAWING_EXTENT - r.width &&
                   r.y <= MAX_DRAWING_EXTENT - r.height;
        }

        inline Rect intersect(Rect a, Rect b) noexcept {
            if (a.width <= 0 || a.height <= 0 || b.width <= 0 ||
                b.height <= 0) {
                return {0, 0, 0, 0};
            }
            const int x = std::max(a.x, b.x);
            const int y = std::max(a.y, b.y);
            return {x, y,
                    std::max(0, std::min(a.x + a.width, b.x + b.width) - x),
                    std::max(0, std::min(a.y + a.height, b.y + b.height) - y)};
        }

        inline std::uint8_t scale(int channel, int alpha) noexcept {
            return static_cast<std::uint8_t>((channel * alpha + 127) / 255);
        }
    }  // namespace raster
}  // namespace view_ferry

#endif  // VIEW_FERRY_RASTER_HPP_
