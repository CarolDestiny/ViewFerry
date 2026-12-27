# Remote read-only pages

**English** · [简体中文](zh/README.md)

Applications implement [`RemoteChannel`](../include/view_ferry/remote_channel.hpp)
to exchange length-delimited records over an authorized, connected transport.
The [page helpers](../include/view_ferry/remote_view.hpp) use the existing
[VFRO and VFOB records](../../../docs/protocol/observation_read_only.md),
which carry window state and its changes. A channel and its session belong
to one caller at a time. Link `ViewFerry::remote` and include
`<view_ferry/remote_view.hpp>`.

## API reference

| Entry | Purpose |
|---|---|
| [`RemoteChannel`](#remotechannel) | Record transport |
| [`remote_send_message`](#remote_send_message) | Send a VFRO record |
| [`remote_receive_message`](#remote_receive_message) | Receive a VFRO record |
| [`remote_publish_page`](#remote_publish_page) | Publish a page and receive its reply |
| [`remote_receive_page`](#remote_receive_page) | Receive and apply a page |

### `RemoteChannel`

```cpp
class RemoteChannel {
public:
    virtual ~RemoteChannel() noexcept = default;
    virtual ErrorCode send(const std::vector<std::uint8_t>& record,
                           unsigned timeout_ms) noexcept = 0;
    virtual ErrorCode receive(std::vector<std::uint8_t>& record,
                              unsigned timeout_ms) noexcept = 0;
};
```

Implement these methods on a connected channel. Each successful call
transfers one complete record within `timeout_ms` milliseconds. Reject
empty records and sizes over `REMOTE_MAX_RECORD_BYTES` before allocating
the receive buffer. This limit is 16 MiB of payload plus the 28-byte VFOB
header. An outgoing record beyond these bounds can return `INVALID_ARGUMENT`.
Reject an invalid incoming record length with `PROTOCOL_ERROR`.

`receive` replaces `record` only on `SUCCESS`. On failure, including a
timeout or connection loss after reading part of a record, it preserves the
caller's vector. Any partial bytes already transferred on the channel remain
consumed or sent. Close an incomplete channel before retrying.

### `remote_send_message`

```cpp
ErrorCode remote_send_message(RemoteChannel& channel,
                              const ObservationReadOnlyMessage& message,
                              unsigned timeout_ms) noexcept;
```

Encodes and sends one control message, such as `HELLO`, `APPLIED` or
`FINISH`. A malformed local message returns `INVALID_ARGUMENT` before
sending. Otherwise transport and allocation errors are returned unchanged.
The input message is borrowed for the duration of the call.

### `remote_receive_message`

```cpp
ErrorCode remote_receive_message(RemoteChannel& channel,
                                 ObservationReadOnlyMessage& message,
                                 unsigned timeout_ms) noexcept;
```

Receives and decodes one control message. Malformed VFRO data returns
`PROTOCOL_ERROR`. Structurally valid messages, including rejection records,
are returned for the caller to interpret in its current session. On any
failure, `message` keeps its previous value.

### `remote_publish_page`

```cpp
ErrorCode remote_publish_page(RemoteChannel& channel,
                              const ObservationReadOnlyMessage& offer,
                              const ObservationTransportBatch& batch,
                              ObservationReadOnlyMessage& reply,
                              unsigned timeout_ms) noexcept;
```

Validates the outgoing offer and frame envelopes, writes the offer and the
complete batch, then waits for one reply. Only a matching `APPLIED` or
`RESYNC` returns `SUCCESS`. Match requires the same session, window and
revision. Advance the host's confirmed cursor after `APPLIED`. A successful
`RESYNC` requests a new connection and a fresh snapshot. Invalid local page
envelopes return `INVALID_ARGUMENT` before sending. Unexpected replies
return `PROTOCOL_ERROR`, and a matching session rejection returns
`PEER_REJECTED`. On failure, `reply` keeps its previous value.

### `remote_receive_page`

```cpp
ErrorCode remote_receive_page(RemoteChannel& channel,
                              std::uint64_t active_session,
                              ObservationSnapshot& state,
                              ObservationReadOnlyMessage& offer,
                              unsigned timeout_ms) noexcept;
```

Pass the active session ID, or zero for the first page of a connection.
Start with `state.window = OBSERVATION_ROOT` when there is no saved snapshot.
On `SUCCESS`, `offer` contains the received control message, and `state`
contains the complete applied page. An empty `CHANGES` page or a valid
`FINISH` keeps `state` unchanged. The caller renders the state before
sending `APPLIED`.

On any failure, both `state` and `offer` keep their previous values. A
recoverable revision gap sends a matching `RESYNC` and returns
`INVALID_STATE` when sending succeeds. If sending fails, the call returns
that error. A session rejection returns `PEER_REJECTED`. Bad frame
envelopes, unsupported replies and cursor mismatches return
`PROTOCOL_ERROR`.

## Example that acknowledges after drawing

Authorize and connect the channel, construct an `ObservationView`, and send
`HELLO` before using this helper. Pass zero for the first page. After a
successful call, use `offer.session` as the active session. Exit the receive
loop after acknowledging `FINISH`. If drawing or acknowledgement fails,
close the channel and request a fresh snapshot. This example links
`ViewFerry::remote` and `ViewFerry::observation_view`.

```cpp
#include <cstdint>
#include <view_ferry/observation_view.hpp>
#include <view_ferry/remote_view.hpp>

view_ferry::ErrorCode draw_next_page(
    view_ferry::RemoteChannel& channel, view_ferry::ObservationView& view,
    std::uint64_t active_session, view_ferry::ObservationSnapshot& state,
    view_ferry::ObservationReadOnlyMessage& offer) noexcept {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr unsigned TIMEOUT_MS = 4000;

    auto status = remote_receive_page(channel, active_session, state, offer,
                                      TIMEOUT_MS);
    if (status != OK) {
        return status;
    }
    if (offer.width) {
        status = view.set_size(offer.width, offer.height);
        if (status != OK) {
            return status;
        }
    }
    if (offer.kind != ObservationReadOnlyKind::FINISH) {
        status = view.apply(state);
        if (status != OK) {
            return status;
        }
    }
    try {
        ObservationReadOnlyMessage reply;
        reply.kind = ObservationReadOnlyKind::APPLIED;
        reply.session = offer.session;
        reply.window = offer.window;
        reply.revision = offer.revision;
        return remote_send_message(channel, reply, TIMEOUT_MS);
    } catch (...) {
        return ErrorCode::OUT_OF_MEMORY;
    }
}
```

## Session steps

1. The viewer sends a VFRO `HELLO` with `remote_send_message`. A viewer
   holding a usable checkpoint can include its previous confirmed cursor.
   For a viewer with no checkpoint, set `state.window = OBSERVATION_ROOT` and
   send a fresh HELLO. The application authorizes the peer and the requested
   window before preparing any shareable page.
2. The host uses its sharing policy and cursor to produce an
   `ObservationTransportPage`. It sends the offer and the batch with
   `remote_publish_page`. A matched `APPLIED` confirms the batch cursor.
   A matched `RESYNC` requests a new connection as described below.
3. The viewer invokes `remote_receive_page` with its active session ID.
   Pass zero for the first page of a connection, including a connection
   resuming from a saved snapshot. The helper validates the batch and
   replaces the prior state only after every change applies. The caller uses
   the returned offer's session ID for later pages, applies the state to its
   view, and sends an `APPLIED` reply with the same session, window, and
   revision. Construct a fresh reply using those fields.
4. An unchanged `CHANGES` page carries the existing cursor and zero data
   records. The viewer can acknowledge it without rebuilding the view. A
   `FINISH` record must match the active session and the latest applied
   cursor. Send it with `remote_send_message`. The viewer receives it via
   `remote_receive_page`, retains its snapshot, and can reply with
   matching `APPLIED` before closing.

## Recovery and limits

A change batch with a recoverable revision gap sends a matching `RESYNC`
within the original time budget. If sending succeeds, the viewer receives
`INVALID_STATE`, with its prior state and output offer preserved. The
viewer closes the channel and sends a fresh HELLO on the next connection.
The host closes the old session on a matching RESYNC and starts the next
session with a fresh snapshot. The viewer can keep displaying the previous
state until the replacement is ready.

Malformed records, unexpected cursor values, mismatched replies, and batch
limit violations return `PROTOCOL_ERROR`. A valid session rejection
returns `PEER_REJECTED`. An invalid local message or an invalid page
envelope returns `INVALID_ARGUMENT` before sending. Transport and allocation
errors retain their error codes. If a transfer fails after sending or
receiving any part of a page, close that channel before retrying.

Each record is at most `REMOTE_MAX_RECORD_BYTES` (16 MiB of payload plus
the 28-byte VFOB header). A page carries at most 1024 data records and
64 MiB of complete VFOB records. All I/O for a page, including its reply on the publishing side
or a RESYNC on the receiving side, shares one steady-clock deadline.
A zero timeout performs no I/O. CPU work to decode and apply a received
batch completes synchronously. Output arguments retain their prior values
on failure.

The channel implementation supplies authentication, encryption, endpoint
policy, framing, and socket or pipe lifetime where applicable. The page
helpers validate the read-only protocol and leave application-level window
selection, permissions, and session lifetime to the caller.
