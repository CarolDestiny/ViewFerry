// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_SEPARATOR_HPP_
#define VIEW_FERRY_SEPARATOR_HPP_

#include <view_ferry/control.hpp>

namespace view_ferry {
    class Separator;
    enum class SeparatorOrientation;
}  // namespace view_ferry

enum class view_ferry::SeparatorOrientation {
    HORIZONTAL,
    VERTICAL,
};

class view_ferry::Separator : public view_ferry::Control {
public:
    Separator() noexcept;
    ~Separator() noexcept override;

    ErrorCode set_orientation(SeparatorOrientation orientation) noexcept;
    ErrorCode orientation(SeparatorOrientation& result) const noexcept;

protected:
    bool on_tab_stop() const noexcept override { return false; }
    const char* on_observation_type() const noexcept override {
        return "separator";
    }
    ErrorCode on_observation_attached() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_SEPARATOR_HPP_
