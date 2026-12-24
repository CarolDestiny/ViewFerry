// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_INTERACTION_WIRE_HPP_
#define VIEW_FERRY_OBSERVATION_INTERACTION_WIRE_HPP_

#include <cstddef>
#include <cstdint>
#include <vector>
#include <view_ferry/observation_interaction.hpp>

namespace view_ferry {
    constexpr std::uint16_t INTERACTION_WIRE_VERSION = 1;
    constexpr std::size_t INTERACTION_WIRE_MAX_ACTION = 64;
    constexpr std::size_t INTERACTION_WIRE_MAX_ARGUMENT = 256;

    // A message carries only request or result fields. Its authenticated
    // transport supplies access policy and client identity separately.
    // All four operations preserve the output when they fail.
    ErrorCode interaction_encode_request(
        const InteractionRequest& request,
        std::vector<std::uint8_t>& result) noexcept;
    ErrorCode interaction_decode_request(const std::uint8_t* bytes,
                                         std::size_t size,
                                         InteractionRequest& result) noexcept;
    ErrorCode interaction_encode_result(
        const InteractionResult& response,
        std::vector<std::uint8_t>& result) noexcept;
    ErrorCode interaction_decode_result(const std::uint8_t* bytes,
                                        std::size_t size,
                                        InteractionResult& result) noexcept;
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_INTERACTION_WIRE_HPP_
