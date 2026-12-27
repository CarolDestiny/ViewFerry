# Remote read-only pages

**English** · [简体中文](zh/README.md)

Applications implement [`RemoteChannel`](../include/view_ferry/remote_channel.hpp)
to exchange length-delimited records over an authorized, connected transport.
The [page helpers](../include/view_ferry/remote_view.hpp) use the existing
[VFRO and VFOB records](../../../docs/protocol/observation_read_only.md),
which carry window state and its changes. A channel and its session belong
to one caller at a time. Link `ViewFerry::remote` and include
`<view_ferry/remote_view.hpp>`.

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
the 28-byte VFOB header). A page carries at most 1024 data records and 64 MiB of complete
VFOB records. All I/O for a page, including its reply on the publishing side
or a RESYNC on the receiving side, shares one steady-clock deadline.
A zero timeout performs no I/O. CPU work to decode and apply a received
batch completes synchronously. Output arguments retain their prior values
on failure.

The channel implementation supplies authentication, encryption, endpoint
policy, framing, and socket or pipe lifetime where applicable. The page
helpers validate the read-only protocol and leave application-level window
selection, permissions, and session lifetime to the caller.
