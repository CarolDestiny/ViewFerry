// SPDX-License-Identifier: Apache-2.0

#include "painted_replica.hpp"

#include <atomic>
#include <utility>

namespace view_ferry {
    namespace observation_view_detail {
        ErrorCode read_fields(const ObservationControl& source,
                              Frame& result) noexcept {
            constexpr auto PREFIX = sizeof(SHARED_FIELD_PREFIX) - 1;
            try {
                auto values = std::make_shared<SharedFields>();
                for (const auto& property : source.properties) {
                    const auto& name = property.name;
                    if (name.compare(0, PREFIX, SHARED_FIELD_PREFIX) != 0) {
                        continue;
                    }
                    const auto field = name.substr(PREFIX);
                    if (values->size() >= MAX_SHARED_FIELDS ||
                        !valid_shared_field(field, property.value) ||
                        !values->emplace(field, property.value).second) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                }
                result = std::move(values);
                return ErrorCode::SUCCESS;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode PaintedReplica::update(const Frame& frame) noexcept {
            std::atomic_store(&frame_, frame);
            bool attached = false;
            const auto status = is_attached(attached);
            return status == ErrorCode::SUCCESS && attached ? invalidate()
                                                            : status;
        }

        void PaintedReplica::on_draw(const ControlDrawEvent& event) noexcept {
            const auto stable = std::atomic_load(&frame_);
            if (stable) {
                painter_.draw(event, *stable);
            }
        }
    }  // namespace observation_view_detail
}  // namespace view_ferry
