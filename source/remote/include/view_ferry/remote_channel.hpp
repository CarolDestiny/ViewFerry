// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_REMOTE_CHANNEL_HPP_
#define VIEW_FERRY_REMOTE_CHANNEL_HPP_

#include <cstddef>
#include <cstdint>
#include <vector>
#include <view_ferry/error.hpp>
#include <view_ferry/observation_wire.hpp>

namespace view_ferry {
    class RemoteChannel;

    constexpr std::size_t REMOTE_MAX_RECORD_BYTES =
        OBSERVATION_WIRE_HEADER_SIZE + OBSERVATION_WIRE_MAX_PAYLOAD;
}  // namespace view_ferry

// A single caller owns a connected channel and the protocol running on it.
// Implementations must bound the entire record transfer by timeout_ms and
// reject empty and oversized records before allocating a receive buffer.
class view_ferry::RemoteChannel {
public:
    virtual ~RemoteChannel() noexcept = default;
    virtual ErrorCode send(const std::vector<std::uint8_t>& record,
                           unsigned timeout_ms) noexcept = 0;
    // Replace record only after a complete record has arrived successfully.
    // Leave it unchanged on failure, including a timeout after partial input.
    virtual ErrorCode receive(std::vector<std::uint8_t>& record,
                              unsigned timeout_ms) noexcept = 0;
};

#endif  // VIEW_FERRY_REMOTE_CHANNEL_HPP_
