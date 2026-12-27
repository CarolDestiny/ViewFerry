// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_VIEW_PAINTED_REPLICA_HPP_
#define VIEW_FERRY_OBSERVATION_VIEW_PAINTED_REPLICA_HPP_

#include <memory>
#include <string>
#include <view_ferry/observation.hpp>
#include <view_ferry/observation_painter.hpp>

namespace view_ferry {
    namespace observation_view_detail {
        using Frame = std::shared_ptr<const SharedFields>;

        ErrorCode read_fields(const ObservationControl& source,
                              Frame& result) noexcept;

        class PaintedReplica final : public Control {
        public:
            PaintedReplica(const std::string& type,
                           ObservationPainter& painter) noexcept
                : type_(type), painter_(painter) {}

            ErrorCode update(const Frame& frame) noexcept;

        private:
            const char* on_observation_type() const noexcept override {
                return type_.c_str();
            }
            bool on_tab_stop() const noexcept override { return false; }
            void on_draw(const ControlDrawEvent& event) noexcept override;
            // Map keys outlive their installed control tree.
            const std::string& type_;
            ObservationPainter& painter_;
            Frame frame_;
        };
    }  // namespace observation_view_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_VIEW_PAINTED_REPLICA_HPP_
