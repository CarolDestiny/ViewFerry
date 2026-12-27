// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_REMOTE_STREAM_HPP_
#define VIEW_FERRY_EXAMPLES_REMOTE_STREAM_HPP_

#include <atomic>
#include <cstdint>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/observation_view.hpp>
#include <view_ferry/remote_view.hpp>

namespace remote {
    using view_ferry::ErrorCode;

    struct Cursor;
    class Replica;

    // Run on the worker that owns this authenticated observer's cursor.
    // INVALID_STATE after RESYNC requires a new connection and HELLO.
    ErrorCode publish(view_ferry::RemoteChannel& channel,
                      view_ferry::MainWindows& window,
                      const view_ferry::ObservationSessionAccessPolicy& policy,
                      const view_ferry::ObservationReadOnlyMessage& hello,
                      std::uint64_t session, Cursor& cursor,
                      const std::atomic<bool>& stopping) noexcept;
}  // namespace remote

// Keep one cursor per authorized observer and sharing policy.
struct remote::Cursor {
    view_ferry::ObservationReadOnlyMessage confirmed;
    unsigned width = 0;
    unsigned height = 0;
    view_ferry::ObservationRevision through = 0;
};

// Process one page at a time. Render snapshot() before acknowledge().
// Reconnect with begin() on a new channel. Call reset() when changing hosts.
// A received page with an unconfirmed ACK requires a new snapshot.
class remote::Replica {
public:
    Replica();
    Replica(const Replica&) = delete;
    Replica& operator=(const Replica&) = delete;

    ErrorCode begin(view_ferry::RemoteChannel& channel,
                    const view_ferry::ObservationView* view = nullptr) noexcept;
    ErrorCode receive(view_ferry::RemoteChannel& channel,
                      view_ferry::ObservationReadOnlyMessage& offer) noexcept;
    ErrorCode acknowledge(view_ferry::RemoteChannel& channel) noexcept;
    const view_ferry::ObservationSnapshot& snapshot() const noexcept;
    void reset() noexcept;

private:
    view_ferry::ObservationSnapshot state_;
    view_ferry::RemoteChannel* channel_ = nullptr;
    std::uint64_t session_ = 0;
    std::uint64_t confirmed_session_ = 0;
    bool awaiting_ack_ = false;
    bool finishing_ = false;
};

#endif  // VIEW_FERRY_EXAMPLES_REMOTE_STREAM_HPP_
