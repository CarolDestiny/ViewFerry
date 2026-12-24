// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_IMAGE_HPP_
#define VIEW_FERRY_IMAGE_HPP_

#include <cstddef>
#include <cstdint>
#include <vector>

#include <view_ferry/control.hpp>

namespace view_ferry {
    class Image;
}  // namespace view_ferry

class view_ferry::Image : public view_ferry::Control {
public:
    Image() noexcept;
    ~Image() noexcept override;

    ErrorCode set_pixels(const Size& size,
                         const std::vector<std::uint8_t>& pixels) noexcept;
    ErrorCode clear() noexcept;
    ErrorCode image_size(Size& result) const noexcept;
    ErrorCode pixels(std::vector<std::uint8_t>& result) const noexcept;
    ErrorCode has_image(bool& result) const noexcept;

protected:
    bool on_tab_stop() const noexcept override { return false; }
    const char* on_observation_type() const noexcept override {
        return "image";
    }
    ErrorCode on_observation_attached() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_IMAGE_HPP_
