// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_SCROLL_VIEW_HPP_
#define VIEW_FERRY_SCROLL_VIEW_HPP_

#include <view_ferry/control.hpp>

namespace view_ferry {
    class ScrollView;
}

class view_ferry::ScrollView : public view_ferry::Control {
public:
    ScrollView() noexcept;
    ~ScrollView() noexcept override;

    ErrorCode set_content(Control& content) noexcept;
    ErrorCode clear_content() noexcept;
    ErrorCode has_content(bool& result) const noexcept;

    ErrorCode set_content_size(const ControlSize& size) noexcept;
    ErrorCode content_size(ControlSize& result) const noexcept;
    ErrorCode viewport_size(ControlSize& result) const noexcept;

    ErrorCode set_scroll_offset(const ControlPosition& offset) noexcept;
    ErrorCode scroll_offset(ControlPosition& result) const noexcept;

protected:
    bool on_tab_stop() const noexcept override { return false; }
    const char* on_observation_type() const noexcept override {
        return "scroll_view";
    }
    ErrorCode on_observation_attached() noexcept override;
    void on_destroy() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_SCROLL_VIEW_HPP_
