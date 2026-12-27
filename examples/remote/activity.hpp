// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_REMOTE_ACTIVITY_HPP_
#define VIEW_FERRY_EXAMPLES_REMOTE_ACTIVITY_HPP_

#include <cstdint>
#include <view_ferry/observation_painter.hpp>

namespace remote {
    constexpr char ACTIVITY_TYPE[] = "view_ferry.activity.v1";
    constexpr unsigned SAMPLES = 32;

    class ActivityPainter final : public view_ferry::ObservationPainter {
    public:
        void draw(const view_ferry::ControlDrawEvent& event,
                  const view_ferry::SharedFields& fields) noexcept override;
    };

    // The station owns a single writer. One change replaces one ring slot.
    class Activity final : public view_ferry::SharedControl {
    public:
        view_ferry::ErrorCode sample() noexcept;

    private:
        const char* on_observation_type() const noexcept override {
            return ACTIVITY_TYPE;
        }
        bool on_tab_stop() const noexcept override { return false; }
        void on_draw_shared(
            const view_ferry::ControlDrawEvent& event,
            const view_ferry::SharedFields& fields) noexcept override {
            painter_.draw(event, fields);
        }

        std::uint64_t tick_ = 0;
        ActivityPainter painter_;
    };
}  // namespace remote

#endif  // VIEW_FERRY_EXAMPLES_REMOTE_ACTIVITY_HPP_
