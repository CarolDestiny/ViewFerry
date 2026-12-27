// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_PAINTER_HPP_
#define VIEW_FERRY_OBSERVATION_PAINTER_HPP_

#include <view_ferry/shared_control.hpp>

namespace view_ferry {
    class ObservationPainter;
}

// The viewer chooses the implementation locally. The host supplies data
// fields only. Both arguments are borrowed for this callback.
class view_ferry::ObservationPainter {
public:
    virtual ~ObservationPainter() noexcept = default;
    virtual void draw(const ControlDrawEvent& event,
                      const SharedFields& fields) noexcept = 0;
};

#endif  // VIEW_FERRY_OBSERVATION_PAINTER_HPP_
