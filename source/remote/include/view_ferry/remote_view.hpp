// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_REMOTE_VIEW_HPP_
#define VIEW_FERRY_REMOTE_VIEW_HPP_

#include <cstdint>
#include <view_ferry/observation_read_only.hpp>
#include <view_ferry/remote_channel.hpp>

namespace view_ferry {
    ErrorCode remote_send_message(RemoteChannel& channel,
                                  const ObservationReadOnlyMessage& message,
                                  unsigned timeout_ms) noexcept;
    ErrorCode remote_receive_message(RemoteChannel& channel,
                                     ObservationReadOnlyMessage& message,
                                     unsigned timeout_ms) noexcept;

    // SUCCESS returns a matching APPLIED or RESYNC receipt. Advance the
    // cursor only for APPLIED. A RESYNC receipt calls for a new connection.
    ErrorCode remote_publish_page(RemoteChannel& channel,
                                  const ObservationReadOnlyMessage& offer,
                                  const ObservationTransportBatch& batch,
                                  ObservationReadOnlyMessage& reply,
                                  unsigned timeout_ms) noexcept;

    // A zero active_session lets the first page establish the session.
    // After applying a page to the view, the caller sends APPLIED. A gap
    // sends RESYNC and returns INVALID_STATE so the caller can reconnect.
    // On any failure state and offer are preserved.
    ErrorCode remote_receive_page(RemoteChannel& channel,
                                  std::uint64_t active_session,
                                  ObservationSnapshot& state,
                                  ObservationReadOnlyMessage& offer,
                                  unsigned timeout_ms) noexcept;
}  // namespace view_ferry

#endif  // VIEW_FERRY_REMOTE_VIEW_HPP_
