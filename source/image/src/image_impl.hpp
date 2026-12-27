// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_IMAGE_IMPL_HPP_
#define VIEW_FERRY_IMAGE_IMPL_HPP_

#include <vector>

#include <view_ferry/image.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <wrl/client.h>
#endif

struct view_ferry::Image::Impl {
    struct PixelsRequest;
    struct ClearRequest;
    struct SizeRequest;

    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    Size image_size = {};
    std::vector<std::uint8_t> pixel_data;

    void refresh() noexcept;
    ErrorCode publish_state() noexcept;

#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> d2d_bitmap;
    std::uint64_t d2d_bitmap_generation = 0;
    Size d2d_bitmap_size = {};
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_IMAGE_IMPL_HPP_
