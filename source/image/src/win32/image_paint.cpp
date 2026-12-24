// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "../image_impl.hpp"

namespace view_ferry {
    ErrorCode Image::Impl::paint(Control& control,
                                 ID2D1HwndRenderTarget& target,
                                 const RECT& client) noexcept {
        auto& state = *static_cast<Image&>(control).impl_;
        const auto background_result = state.host.fill_background(
            client, D2D1::ColorF(state.host.theme.background));
        if (background_result != ErrorCode::SUCCESS) {
            return background_result;
        }
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        if (width <= 0 || height <= 0 || state.pixel_data.empty()) {
            return ErrorCode::SUCCESS;
        }
        const auto bitmap_size = D2D1::SizeU(
            static_cast<UINT32>(state.image_size.width),
            static_cast<UINT32>(state.image_size.height));
        const auto properties = D2D1::BitmapProperties(
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                              D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.0f, 96.0f);
        if (!state.d2d_bitmap ||
            state.d2d_bitmap_generation != state.host.d2d_generation ||
            state.d2d_bitmap_size.width != state.image_size.width ||
            state.d2d_bitmap_size.height != state.image_size.height) {
            state.d2d_bitmap.Reset();
            if (FAILED(target.CreateBitmap(
                    bitmap_size, state.pixel_data.data(),
                    static_cast<UINT32>(state.image_size.width * 4), properties,
                    state.d2d_bitmap.GetAddressOf()))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            state.d2d_bitmap_generation = state.host.d2d_generation;
            state.d2d_bitmap_size = state.image_size;
        }
        const auto destination = D2D1::RectF(
            0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
        target.DrawBitmap(state.d2d_bitmap.Get(), destination, 1.0f,
                          D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry
