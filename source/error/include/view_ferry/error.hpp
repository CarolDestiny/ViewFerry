// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_ERROR_HPP_
#define VIEW_FERRY_ERROR_HPP_

#include <cstdint>

namespace view_ferry {
    enum class ErrorCode : std::uint32_t;
}  // namespace view_ferry

// The upper 16 bits identify the category, the lower 16 bits the result.
enum class view_ferry::ErrorCode : std::uint32_t {
    SUCCESS = 0x00000000,

    // Common
    INVALID_ARGUMENT = 0x00000001,
    INVALID_STATE = 0x00000002,
    OUT_OF_MEMORY = 0x00000003,
    ALREADY_CONSTRUCTED = 0x00000004,
    NOT_CONSTRUCTED = 0x00000005,
    DESTRUCTION_FAILED = 0x00000006,

    // Threads and synchronization
    THREAD_START_FAILED = 0x00010001,
    THREAD_JOIN_FAILED = 0x00010002,
    SELF_JOIN = 0x00010003,

    // Windows
    WINDOW_CREATION_FAILED = 0x00020001,
    WINDOW_OPERATION_FAILED = 0x00020002,
    WINDOW_CLOSING = 0x00020003,
    WINDOW_CLASS_REGISTRATION_FAILED = 0x00020004,

    // Models
    MODEL_READ_ONLY = 0x00030001,
    MODEL_INDEX_OUT_OF_RANGE = 0x00030002,
    MODEL_REVISION_EXHAUSTED = 0x00030003,
    MODEL_SUBSCRIPTION_FAILED = 0x00030004,
    MODEL_HISTORY_UNAVAILABLE = 0x00030005,

    // Remote sessions
    TRANSPORT_FAILED = 0x00040001,
    TRANSPORT_TIMEOUT = 0x00040002,
    PEER_REJECTED = 0x00040003,
    PROTOCOL_ERROR = 0x00040004,
};

#endif  // VIEW_FERRY_ERROR_HPP_
