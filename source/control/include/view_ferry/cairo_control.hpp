// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_CAIRO_CONTROL_HPP_
#define VIEW_FERRY_CAIRO_CONTROL_HPP_

#ifdef VIEW_FERRY_HAS_CAIRO
#include <cairo.h>

#include <view_ferry/control.hpp>

namespace view_ferry {
    class CairoControl;
    struct CairoDrawEvent;
}  // namespace view_ferry

struct view_ferry::CairoDrawEvent {
    ControlSize size;
    Theme theme;
    // Borrowed only for this call. Coordinates are local to the full control.
    cairo_t* context;
};

class view_ferry::CairoControl : public view_ferry::Control {
public:
    ~CairoControl() noexcept override = default;

protected:
    CairoControl() noexcept;

    // The context draws directly into the visible part of the window frame.
    virtual ErrorCode on_draw_cairo(const CairoDrawEvent& event) noexcept = 0;
};

#endif  // VIEW_FERRY_HAS_CAIRO
#endif  // VIEW_FERRY_CAIRO_CONTROL_HPP_
