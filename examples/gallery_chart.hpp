// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_GALLERY_CHART_HPP_
#define VIEW_FERRY_EXAMPLES_GALLERY_CHART_HPP_

#ifdef _WIN32
#include <d2d1.h>
#include <wrl/client.h>

#include <view_ferry/d2d1_control.hpp>
#else
#include <view_ferry/cairo_control.hpp>
#endif

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include <view_ferry/context_menu.hpp>

namespace demo {
    namespace chart_detail {
#ifdef _WIN32
        using NativeControl = view_ferry::D2D1Control;
#else
        using NativeControl = view_ferry::CairoControl;
#endif
        // Both native painters use the same fixed sample.
        constexpr float SAMPLES[] = {12, 28, 23, 36, 58, 42, 39, 64,
                                     70, 51, 48, 66, 82, 61, 52, 33,
                                     39, 47, 44, 59, 72, 90, 76, 83};
        constexpr int COUNT = sizeof(SAMPLES) / sizeof(SAMPLES[0]);
    }  // namespace chart_detail

    class GalleryChart final : public chart_detail::NativeControl {
    private:
        using ErrorCode = view_ferry::ErrorCode;
        using MouseEvent = view_ferry::MouseEvent;
        using MouseButton = view_ferry::MouseButton;

#ifdef _WIN32
        ErrorCode on_draw_d2d1(
            const view_ferry::D2D1DrawEvent& event) noexcept override {
            auto& target = event.target;
            const auto& colors = event.theme;
            if (generation_ != event.target_generation || !brush_) {
                brush_.Reset();
                if (FAILED(target.CreateSolidColorBrush(
                        D2D1::ColorF(colors.surface), brush_.GetAddressOf()))) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                generation_ = event.target_generation;
            }
            const float width = static_cast<float>(event.size.width);
            const float height = static_cast<float>(event.size.height);
            if (width < 40 || height < 40) {
                return ErrorCode::SUCCESS;
            }
            auto* brush = brush_.Get();
            const auto panel =
                D2D1::RoundedRect(D2D1::RectF(1, 1, width - 1, height - 1),
                                  colors.radius, colors.radius);
            brush->SetColor(D2D1::ColorF(colors.surface));
            target.FillRoundedRectangle(panel, brush);
            if (focused_) {
                brush->SetColor(D2D1::ColorF(colors.focus));
                target.DrawRoundedRectangle(panel, brush, 2);
            }

            using namespace chart_detail;
            const float left = 14;
            const float bottom = height - 14;
            const float step = (width - 2 * left) / COUNT;
            const float unit = (height - 28) / 100;
            if (grid_) {
                brush->SetColor(D2D1::ColorF(colors.border, 0.55f));
                for (int level = 0; level <= 100; level += 25) {
                    const float y = bottom - unit * level;
                    target.DrawLine(D2D1::Point2F(left, y),
                                    D2D1::Point2F(width - left, y), brush);
                }
            }
            D2D1_POINT_2F previous = {};
            for (int i = 0; i < COUNT; ++i) {
                const float x = left + (i + 0.5f) * step;
                const auto point = D2D1::Point2F(x, bottom - SAMPLES[i] * unit);
                if (bars_) {
                    brush->SetColor(D2D1::ColorF(
                        colors.accent, i + 1 == COUNT ? 1.0f : 0.75f));
                    const float half = step * 0.34f;
                    target.FillRoundedRectangle(
                        D2D1::RoundedRect(
                            D2D1::RectF(x - half, point.y, x + half, bottom), 2,
                            2),
                        brush);
                } else {
                    brush->SetColor(D2D1::ColorF(colors.accent));
                    if (i > 0) {
                        target.DrawLine(previous, point, brush, 2.5f);
                    }
                    if (i + 1 == COUNT) {
                        target.FillEllipse(D2D1::Ellipse(point, 4, 4), brush);
                    }
                }
                previous = point;
            }
            return ErrorCode::SUCCESS;
        }

#else
        static void color(cairo_t* target, std::uint32_t rgb,
                          double alpha = 1) noexcept {
            cairo_set_source_rgba(target, ((rgb >> 16) & 255) / 255.0,
                                  ((rgb >> 8) & 255) / 255.0,
                                  (rgb & 255) / 255.0, alpha);
        }

        static void rounded(cairo_t* cr, double x, double y, double w, double h,
                            double radius) noexcept {
            constexpr double PI = 3.14159265358979323846;
            const auto r = std::min(radius, std::min(w, h) / 2);
            cairo_new_sub_path(cr);
            cairo_arc(cr, x + w - r, y + r, r, -PI / 2, 0);
            cairo_arc(cr, x + w - r, y + h - r, r, 0, PI / 2);
            cairo_arc(cr, x + r, y + h - r, r, PI / 2, PI);
            cairo_arc(cr, x + r, y + r, r, PI, 3 * PI / 2);
            cairo_close_path(cr);
        }

        ErrorCode on_draw_cairo(
            const view_ferry::CairoDrawEvent& event) noexcept override {
            using namespace chart_detail;
            auto* cr = event.context;
            const auto& colors = event.theme;
            const double width = event.size.width;
            const double height = event.size.height;
            if (width < 40 || height < 40) {
                return ErrorCode::SUCCESS;
            }
            rounded(cr, 1, 1, width - 2, height - 2, colors.radius);
            color(cr, colors.surface);
            cairo_fill_preserve(cr);
            if (focused_) {
                color(cr, colors.focus);
                cairo_set_line_width(cr, 2);
                cairo_stroke(cr);
            }
            cairo_new_path(cr);
            const double left = 14;
            const double bottom = height - 14;
            const double step = (width - 2 * left) / COUNT;
            const double unit = (height - 28) / 100;
            if (grid_) {
                color(cr, colors.border, 0.55);
                cairo_set_line_width(cr, 1);
                for (int level = 0; level <= 100; level += 25) {
                    const double y = bottom - unit * level;
                    cairo_move_to(cr, left, y);
                    cairo_line_to(cr, width - left, y);
                }
                cairo_stroke(cr);
            }
            color(cr, colors.accent);
            cairo_set_line_width(cr, 2.5);
            cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
            for (int i = 0; i < COUNT; ++i) {
                const double x = left + (i + 0.5) * step;
                const double y = bottom - SAMPLES[i] * unit;
                if (bars_) {
                    color(cr, colors.accent, i + 1 == COUNT ? 1.0 : 0.75);
                    const double half = step * 0.34;
                    rounded(cr, x - half, y, 2 * half, bottom - y, 2);
                    cairo_fill(cr);
                } else if (i == 0) {
                    cairo_move_to(cr, x, y);
                } else {
                    cairo_line_to(cr, x, y);
                    if (i + 1 == COUNT) {
                        cairo_stroke(cr);
                        cairo_arc(cr, x, y, 4, 0, 6.283185307179586);
                        cairo_fill(cr);
                    }
                }
            }
            return ErrorCode::SUCCESS;
        }
#endif

        void open_menu(view_ferry::ControlPosition position) noexcept {
            try {
                std::vector<view_ferry::MenuItem> options(4);
                options[0].id = "line";
                options[0].text = "Line chart";
                options[0].checked = !bars_;
                options[1].id = "bars";
                options[1].text = "Bar chart";
                options[1].checked = bars_;
                options[2].id = "separator";
                options[2].kind = view_ferry::MenuItemKind::SEPARATOR;
                options[2].enabled = false;
                options[3].id = "grid";
                options[3].text = "Show grid";
                options[3].checked = grid_;
                std::string command;
                const auto status = view_ferry::ContextMenu::show(
                    *this, position, options, command);
                if (status != ErrorCode::SUCCESS) {
                    (void)set_error(true);
                    return;
                }
                (void)set_error(false);
                if (!command.empty()) {
                    if (command == "grid") {
                        grid_ = !grid_;
                    } else {
                        bars_ = command == "bars";
                    }
                    (void)invalidate();
                }
            } catch (...) {
                (void)set_error(true);
            }
        }

        void on_mouse_down(const MouseEvent& event) noexcept override {
            if (event.button == MouseButton::LEFT ||
                event.button == MouseButton::RIGHT) {
                (void)focus();
            }
        }

        bool on_context_menu(
            const view_ferry::ContextMenuEvent& event) noexcept override {
            open_menu(event.keyboard ? view_ferry::ControlPosition{16, 16}
                                     : event.position);
            return true;
        }

        void on_focus_gained() noexcept override {
            focused_ = true;
            (void)invalidate();
        }

        void on_focus_lost() noexcept override {
            focused_ = false;
            (void)invalidate();
        }

        void on_destroy() noexcept override {
#ifdef _WIN32
            brush_.Reset();
#endif
            focused_ = false;
        }

#ifdef _WIN32
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
        std::uint64_t generation_ = 0;
#endif
        bool bars_ = false;
        bool grid_ = true;
        bool focused_ = false;
    };
}  // namespace demo

#endif  // VIEW_FERRY_EXAMPLES_GALLERY_CHART_HPP_
