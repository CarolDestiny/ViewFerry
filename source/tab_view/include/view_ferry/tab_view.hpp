// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TAB_VIEW_HPP_
#define VIEW_FERRY_TAB_VIEW_HPP_

#include <cstddef>
#include <string>
#include <view_ferry/control.hpp>

namespace view_ferry {
    class TabView;
}

class view_ferry::TabView : public view_ferry::Control {
public:
    static constexpr std::size_t NO_SELECTION = static_cast<std::size_t>(-1);

    TabView() noexcept;
    ~TabView() noexcept override;

    ErrorCode add_page(Control& page, const std::string& title) noexcept;
    ErrorCode remove_page(Control& page) noexcept;
    ErrorCode set_title(Control& page, const std::string& title) noexcept;
    ErrorCode title(Control& page, std::string& result) const noexcept;
    ErrorCode page_count(std::size_t& result) const noexcept;
    ErrorCode set_current_index(std::size_t index) noexcept;
    ErrorCode current_index(std::size_t& result) const noexcept;

protected:
    virtual void on_selection_edited(std::size_t) noexcept {}

    const char* on_observation_type() const noexcept override {
        return "tab_view";
    }
    ErrorCode on_observation_attached() noexcept override;
    void on_destroy() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
    ErrorCode on_layout() noexcept override;
    void on_mouse_down(const MouseEvent& event) noexcept override;
    void on_mouse_up(const MouseEvent& event) noexcept override;
    void on_mouse_capture_lost() noexcept override;
    void on_cancel_interaction() noexcept override;
    void on_key_down(const KeyEvent& event) noexcept override;
};

#endif  // VIEW_FERRY_TAB_VIEW_HPP_
