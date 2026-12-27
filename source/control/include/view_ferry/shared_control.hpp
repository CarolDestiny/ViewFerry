// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_SHARED_CONTROL_HPP_
#define VIEW_FERRY_SHARED_CONTROL_HPP_

#include <cstddef>
#include <map>
#include <string>
#include <view_ferry/control.hpp>

namespace view_ferry {
    using SharedFields = std::map<std::string, std::string>;
    class SharedControl;

    constexpr char SHARED_FIELD_PREFIX[] = "data.";
    constexpr std::size_t MAX_SHARED_FIELDS = 256;

    // The name is the local field name, before adding the observation prefix.
    bool valid_shared_field(const std::string& name,
                            const std::string& value) noexcept;
}  // namespace view_ferry

// A custom control can share selected data while keeping its drawing code
// and input handlers local. A field named "peak" is observed as "data.peak".
class view_ferry::SharedControl : public view_ferry::Control {
public:
    ~SharedControl() noexcept override;

    ErrorCode fields(SharedFields& result) const noexcept;

protected:
    SharedControl() noexcept;
    ErrorCode set_field(const std::string& name,
                        const std::string& value) noexcept;

    // The snapshot stays valid until the drawing callback returns.
    virtual void on_draw_shared(const ControlDrawEvent& event,
                                const SharedFields& fields) noexcept = 0;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_observation_attached() noexcept final;
    void on_draw(const ControlDrawEvent& event) noexcept final;
};

#endif  // VIEW_FERRY_SHARED_CONTROL_HPP_
