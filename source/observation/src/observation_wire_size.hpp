// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_WIRE_SIZE_HPP_
#define VIEW_FERRY_OBSERVATION_WIRE_SIZE_HPP_

#include <cstddef>
#include <view_ferry/observation_wire.hpp>

namespace view_ferry {
    namespace observation_detail {
        // V1 uses one kind byte and an eight-byte identity. ADD carries an
        // extra parent ID. Each text field has a four-byte length prefix.
        inline bool change_frame_size(ObservationChangeKind kind,
                                      std::size_t text_bytes,
                                      std::size_t& bytes) noexcept {
            std::size_t fixed = 1 + 8;
            switch (kind) {
                case ObservationChangeKind::ADD:
                    fixed += 8 + 4;
                    break;
                case ObservationChangeKind::REMOVE:
                    break;
                case ObservationChangeKind::PROPERTY:
                    fixed += 4 + 4;
                    break;
                case ObservationChangeKind::ACTION:
                    fixed += 4;
                    break;
                default:
                    return false;
            }
            if (text_bytes > OBSERVATION_WIRE_MAX_PAYLOAD - fixed) {
                return false;
            }
            bytes = OBSERVATION_WIRE_HEADER_SIZE + fixed + text_bytes;
            return true;
        }

        inline bool change_frame_size(const ObservationChange& change,
                                      std::size_t& bytes) noexcept {
            std::size_t text_bytes = 0;
            switch (change.kind) {
                case ObservationChangeKind::ADD:
                    text_bytes = change.type.size();
                    break;
                case ObservationChangeKind::REMOVE:
                    break;
                case ObservationChangeKind::PROPERTY:
                    text_bytes = change.property_name.size();
                    if (text_bytes > OBSERVATION_WIRE_MAX_PAYLOAD ||
                        change.property_value.size() >
                            OBSERVATION_WIRE_MAX_PAYLOAD - text_bytes) {
                        return false;
                    }
                    text_bytes += change.property_value.size();
                    break;
                case ObservationChangeKind::ACTION:
                    text_bytes = change.action.size();
                    break;
                default:
                    return false;
            }
            return change_frame_size(change.kind, text_bytes, bytes);
        }
    }  // namespace observation_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_WIRE_SIZE_HPP_
