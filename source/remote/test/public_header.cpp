// SPDX-License-Identifier: Apache-2.0

#include <type_traits>
#include <utility>
#include <view_ferry/remote_view.hpp>

namespace {
    using namespace view_ferry;
    using Message = ObservationReadOnlyMessage;

    static_assert(std::has_virtual_destructor<RemoteChannel>::value,
                  "Channel implementations have a virtual destructor");
    static_assert(noexcept(remote_send_message(std::declval<RemoteChannel&>(),
                                               std::declval<const Message&>(),
                                               4000)),
                  "Sending a message cannot throw");
    static_assert(
        noexcept(remote_receive_page(std::declval<RemoteChannel&>(), 0,
                                     std::declval<ObservationSnapshot&>(),
                                     std::declval<Message&>(), 4000)),
        "Receiving a page cannot throw");
    static_assert(REMOTE_MAX_RECORD_BYTES == OBSERVATION_WIRE_HEADER_SIZE +
                                                 OBSERVATION_WIRE_MAX_PAYLOAD,
                  "Each channel must accommodate a complete VFOB frame");
}  // namespace
