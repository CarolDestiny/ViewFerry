// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_CONTROL_HPP_
#define VIEW_FERRY_CONTROL_HPP_

namespace view_ferry {
    class Control;
}  // namespace view_ferry

class view_ferry::Control {
public:
    virtual ~Control() noexcept = default;
};

#endif  // VIEW_FERRY_CONTROL_HPP_
