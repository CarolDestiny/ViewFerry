// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_RESPONSIVE_HPP_
#define VIEW_FERRY_EXAMPLES_RESPONSIVE_HPP_

#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/scroll_view.hpp>

namespace demo {
    using namespace view_ferry;

    inline PanelFlowLayout column(int padding = 0, int gap = -1) noexcept {
        PanelFlowLayout layout;
        layout.mode = PanelLayoutMode::COLUMN;
        layout.padding = {padding, padding, padding, padding};
        layout.gap = gap;
        return layout;
    }

    inline PanelFlowLayout grid(int breakpoint, unsigned columns = 2) noexcept {
        auto layout = column();
        layout.mode = PanelLayoutMode::GRID;
        layout.columns = columns;
        layout.collapse_below = breakpoint;
        return layout;
    }

    inline PanelFlowLayout row(int breakpoint = 0) noexcept {
        auto layout = column();
        layout.mode = PanelLayoutMode::ROW;
        layout.collapse_below = breakpoint;
        return layout;
    }

    inline LayoutConstraints field(int minimum = 32) noexcept {
        LayoutConstraints value;
        value.width = layout_stretch();
        value.height = layout_content();
        value.min_height = minimum;
        value.vertical_alignment = LayoutAlignment::CENTER;
        return value;
    }

    inline LayoutConstraints band(int height) noexcept {
        LayoutConstraints value;
        value.width = layout_stretch();
        value.height = layout_pixels(static_cast<float>(height));
        return value;
    }

    inline LayoutConstraints caption(int width) noexcept {
        auto value = field();
        value.width = layout_pixels(static_cast<float>(width));
        return value;
    }

    inline bool mount(MainWindows& window, ScrollView& viewport,
                      Panel& page) noexcept {
        constexpr auto ok = ErrorCode::SUCCESS;
        return viewport.set_auto_size(true) == ok &&
               viewport.set_vertical_scrollbar(true) == ok &&
               window.attach(viewport) == ok &&
               window.set_layout(viewport, {}) == ok &&
               viewport.set_content(page) == ok && window.relayout() == ok;
    }

    class ThemeButton final : public Button {
    public:
        void bind(MainWindows& window) noexcept { window_ = &window; }

    private:
        void on_click(const ButtonClickEvent&) noexcept override {
            if (window_ &&
                window_->set_theme(dark_ ? light_theme() : dark_theme()) ==
                    ErrorCode::SUCCESS) {
                dark_ = !dark_;
                (void)set_text(dark_ ? "Light theme" : "Dark theme");
            }
        }
        MainWindows* window_ = nullptr;
        bool dark_ = false;
    };
}  // namespace demo

#endif  // VIEW_FERRY_EXAMPLES_RESPONSIVE_HPP_
