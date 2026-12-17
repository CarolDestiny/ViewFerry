// SPDX-License-Identifier: Apache-2.0

#include <new>

#include "raster.hpp"

namespace view_ferry {
    ErrorCode DrawingSurface::reset(Size size, Color background) noexcept {
        if (!raster::valid(size) ||
            size.width > MAX_DRAWING_PIXELS / size.height) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const int bytes = size.width * size.height * 4;
        const auto old = context_.bounds_;
        if (!storage_ || old.width != size.width || old.height != size.height) {
            auto* next = new (std::nothrow) std::uint8_t[bytes];
            if (!next) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            storage_.reset(next);
        }
        context_.pixels_ = storage_.get();
        context_.bounds_ = {0, 0, size.width, size.height};
        context_.clip_ = context_.bounds_;
        const auto b = raster::scale(background.b, background.a);
        const auto g = raster::scale(background.g, background.a);
        const auto r = raster::scale(background.r, background.a);
        for (int i = 0; i < bytes; i += 4) {
            storage_[i] = b;
            storage_[i + 1] = g;
            storage_[i + 2] = r;
            storage_[i + 3] = background.a;
        }
        return ErrorCode::SUCCESS;
    }

    Rect DrawingContext::bounds() const noexcept { return bounds_; }

    ErrorCode DrawingContext::set_clip(Rect rect) noexcept {
        if (!pixels_) {
            return ErrorCode::INVALID_STATE;
        }
        if (!raster::valid(rect)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        clip_ = raster::intersect(rect, bounds_);
        return ErrorCode::SUCCESS;
    }

    void DrawingContext::blend(int x, int y, Color color) noexcept {
        // Callers clip before addressing the buffer. Round each product
        // separately so every backend gets identical premultiplied bytes.
        auto* p = pixels_ + 4 * (y * bounds_.width + x);
        const int inverse = 255 - color.a;
        p[0] = raster::scale(color.b, color.a) + raster::scale(p[0], inverse);
        p[1] = raster::scale(color.g, color.a) + raster::scale(p[1], inverse);
        p[2] = raster::scale(color.r, color.a) + raster::scale(p[2], inverse);
        p[3] = color.a + raster::scale(p[3], inverse);
    }
}  // namespace view_ferry
