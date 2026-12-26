// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_D2D1_CONTROL_HPP_
#define VIEW_FERRY_D2D1_CONTROL_HPP_

#ifdef _WIN32
#include <cstdint>
#include <view_ferry/control.hpp>

struct ID2D1RenderTarget;

namespace view_ferry {
    class D2D1Control;
    struct D2D1DrawEvent;
}  // namespace view_ferry

struct view_ferry::D2D1DrawEvent {
    ControlSize size;
    // Snapshot for this frame, including across reentrant API calls.
    Theme theme;
    // Discard target-dependent resources when this value changes.
    std::uint64_t target_generation;
    // Borrowed in the draw callback on the owning UI thread only.
    ID2D1RenderTarget& target;
};

class view_ferry::D2D1Control : public view_ferry::Control {
public:
    ~D2D1Control() noexcept override = default;

protected:
    D2D1Control() noexcept;

    // Draw in client coordinates. ViewFerry owns the draw session and clip.
    virtual ErrorCode on_draw_d2d1(const D2D1DrawEvent& event) noexcept = 0;
};

#endif  // _WIN32
#endif  // VIEW_FERRY_D2D1_CONTROL_HPP_
