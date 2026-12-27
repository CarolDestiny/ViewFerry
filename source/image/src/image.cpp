// SPDX-License-Identifier: Apache-2.0

#include <limits>
#include <new>

#include "image_impl.hpp"

namespace view_ferry {
    namespace {
        bool valid_size(const Size& size) noexcept {
            if (size.width <= 0 || size.height <= 0 ||
                size.width > MAX_DRAWING_EXTENT ||
                size.height > MAX_DRAWING_EXTENT) {
                return false;
            }
            const auto width = static_cast<std::uint64_t>(size.width);
            const auto height = static_cast<std::uint64_t>(size.height);
            return width * height <=
                   static_cast<std::uint64_t>(MAX_DRAWING_PIXELS);
        }

        bool expected_bytes(const Size& size, std::size_t& result) noexcept {
            if (!valid_size(size)) {
                return false;
            }
            const auto width = static_cast<std::uint64_t>(size.width);
            const auto height = static_cast<std::uint64_t>(size.height);
            const auto pixels = width * height;
            if (pixels > static_cast<std::uint64_t>(
                             std::numeric_limits<std::size_t>::max() / 4)) {
                return false;
            }
            result = static_cast<std::size_t>(pixels * 4);
            return true;
        }

        ErrorCode publish_integer(control_detail::Backend& host,
                                  const char* name, int value) noexcept {
            try {
                return host.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
    }  // namespace

    struct Image::Impl::PixelsRequest final
        : control_detail::ExtensionRequest {
        explicit PixelsRequest(Impl& state) noexcept : state(state) {}

        Impl& state;
        Size size = {};
        std::vector<std::uint8_t> pixels;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                try {
                    size = state.image_size;
                    pixels = state.pixel_data;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                return ErrorCode::SUCCESS;
            }
            std::size_t expected = 0;
            if (!expected_bytes(size, expected) || pixels.size() != expected) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            try {
                state.pixel_data.swap(pixels);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            state.image_size = size;
#ifdef _WIN32
            state.d2d_bitmap.Reset();
            state.d2d_bitmap_generation = 0;
            state.d2d_bitmap_size = {};
#endif
            state.refresh();
            return state.publish_state();
        }
    };

    struct Image::Impl::ClearRequest final : control_detail::ExtensionRequest {
        explicit ClearRequest(Impl& state) noexcept : state(state) {}

        Impl& state;

        ErrorCode apply() noexcept override {
            state.pixel_data.clear();
            state.image_size = {};
#ifdef _WIN32
            state.d2d_bitmap.Reset();
            state.d2d_bitmap_generation = 0;
            state.d2d_bitmap_size = {};
#endif
            state.refresh();
            return state.publish_state();
        }
    };

    struct Image::Impl::SizeRequest final : control_detail::ExtensionRequest {
        explicit SizeRequest(Impl& state) noexcept : state(state) {}

        Impl& state;
        Size size = {};
        bool has_image = false;

        ErrorCode apply() noexcept override {
            size = state.image_size;
            has_image = !state.pixel_data.empty();
            return ErrorCode::SUCCESS;
        }
    };

    Image::Image() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            host->native_paint = &Impl::paint;
#endif
        }
    }

    Image::~Image() noexcept { delete impl_; }

    ErrorCode Image::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Image::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_state() : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Image::set_pixels(
        const Size& size, const std::vector<std::uint8_t>& pixels) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::PixelsRequest request(*impl_);
        request.write = true;
        request.size = size;
        try {
            request.pixels = pixels;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Image::clear() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ClearRequest request(*impl_);
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Image::image_size(Size& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::SizeRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.size;
        }
        return status;
    }

    ErrorCode Image::pixels(std::vector<std::uint8_t>& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::PixelsRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result.swap(request.pixels);
        }
        return status;
    }

    ErrorCode Image::has_image(bool& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::SizeRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.has_image;
        }
        return status;
    }

    void Image::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }

    ErrorCode Image::Impl::publish_state() noexcept {
        auto result = publish_integer(host, "image_width", image_size.width);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        result = publish_integer(host, "image_height", image_size.height);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        return publish_integer(host, "has_image", pixel_data.empty() ? 0 : 1);
    }
}  // namespace view_ferry
