// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_WIRE_SIZE_HPP_
#define VIEW_FERRY_OBSERVATION_WIRE_SIZE_HPP_

#include <cstddef>
#include <view_ferry/observation_wire.hpp>

namespace view_ferry {
    namespace observation_detail {
        // Compute the complete v1 frame size without allocating or copying
        // strings. The encoder checks UTF-8 and all semantic requirements.
        inline bool change_frame_size(const ObservationChange& change,
                                      std::size_t& bytes) noexcept {
            std::size_t payload = 1 + 8;  // Kind and identity.
            const auto add_string = [&](const std::string& value) {
                if (payload > OBSERVATION_WIRE_MAX_PAYLOAD - 4 ||
                    value.size() > OBSERVATION_WIRE_MAX_PAYLOAD - 4 - payload) {
                    return false;
                }
                payload += 4 + value.size();
                return true;
            };
            switch (change.kind) {
                case ObservationChangeKind::ADD:
                    payload += 8;
                    if (!add_string(change.type)) {
                        return false;
                    }
                    break;
                case ObservationChangeKind::REMOVE:
                    break;
                case ObservationChangeKind::PROPERTY:
                    if (!add_string(change.property_name) ||
                        !add_string(change.property_value)) {
                        return false;
                    }
                    break;
                case ObservationChangeKind::ACTION:
                    if (!add_string(change.action)) {
                        return false;
                    }
                    break;
                default:
                    return false;
            }
            bytes = OBSERVATION_WIRE_HEADER_SIZE + payload;
            return true;
        }
    }  // namespace observation_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_WIRE_SIZE_HPP_
