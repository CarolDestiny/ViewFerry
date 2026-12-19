<!-- SPDX-License-Identifier: Apache-2.0 -->

# Observation transport adapter boundary

**English** · [简体中文](zh/observation_transport.md)

This document defines the boundary between the transport-independent ViewFerry
observation model and a future socket, pipe, or embedded transport. It does not
choose a networking library and does not add a transport dependency to the
observation module.

## Responsibilities

The adapter owns one connection's delivery state. It accepts a session hello,
obtains the current `ObservationSessionHostState`, and calls
`observation_session_decide()` before sending any state. The host remains the
authority for the window identity, revision order, visibility policy, and
action permission.

The adapter translates only these logical results into wire frames.

| Session decision | Frames sent |
| --- | --- |
| `SNAPSHOT` | One encoded snapshot at the current host revision |
| `CHANGES` | Every retained change after the viewer's last applied revision |
| `REJECTED` | No observation frame. The connection receives a diagnostic outcome |

The adapter must keep the snapshot and its subscription cursor from one atomic
handoff together. It must not read a new snapshot after deciding to send
changes. A change batch is published in increasing revision order and retains
the source window identity in every frame.

## Connection state

Each connection has an independent state record.

1. `NEW` accepts one hello and has no viewer state.
2. `SYNCHRONIZING` owns the selected snapshot or change batch until all frames
   have been handed to the transport.
3. `LIVE` records the last revision acknowledged by the viewer, if the chosen
   transport provides acknowledgements.
4. `CLOSED` releases connection resources and rejects further sends.

The adapter does not mutate the host when a connection closes. A reconnect
creates a new connection state and repeats the session decision with the
viewer's last applied window and revision.

## Ordering and failure

The adapter sends one complete ViewFerry frame at a time. Partial writes are a
transport concern, while frame boundaries and byte order are defined by the
[observation wire envelope](observation_wire.md). A failed write does not
advance the viewer cursor. The adapter either retries the same frame under the
transport's policy or closes the connection and lets the viewer reconnect.

Malformed hello data, an unsupported protocol version, an unavailable window,
or an invalid revision produces a diagnostic outcome without observation
frames. A wire encoding failure also stops that connection and leaves the host
unchanged. A gap discovered while filtering or collecting changes requires a
fresh snapshot decision.

Authentication, authorization, encryption, compression, rate limiting,
heartbeats, and retransmission policy remain outside this boundary. They may
reject or close a connection, but they must not rewrite host revisions or
silently discard a logical change.

## Concurrency and ownership

The host supplies per-operation thread safety for its observation methods. The
adapter must keep the `ObservationHost` alive while it reads a snapshot or
change batch. Connection objects may be handled on separate transport threads,
but each connection must serialize its own send order. The adapter must not
invoke a UI callback while holding a host observation lock.

This boundary is intentionally small. A later implementation may map it to
TCP, named pipes, WebSocket, or another transport without changing the
observation model or the wire envelope.

## Current in-memory seam

The observation module exposes `ObservationTransportConnection` as a small
delivery seam before a real transport is selected. The caller supplies an
`ObservationTransportBatch` containing either one snapshot frame or an ordered
change-frame batch. `begin()` rejects incomplete wire frames, mixed windows,
wrong frame kinds, and non-increasing revisions. It copies an accepted batch
so the caller can release its encoding buffers immediately.

An `ObservationTransportSink` receives one complete frame from `send_next()`.
When the sink returns an error, the connection keeps the same frame pending and
does not advance its cursor. A successful call advances exactly one frame. An
empty change batch is already live because there is no frame to deliver. The
connection exposes `NEW`, `SYNCHRONIZING`, `LIVE`, and `CLOSED` states and keeps
the last sent and acknowledged revisions separate. Beginning a new empty change
batch clears both revision cursors because it establishes a live connection with
no delivered frame. This interface is a testable boundary for future sockets,
named pipes, or embedded transports. It does not
perform host reads, authorization, retries, or application callbacks.

The sink call boundary is one complete encoded frame. A multi-frame batch makes
one sink call per frame in increasing revision order, with no concatenation or
partial-frame contract at this layer.

`ObservationTransportQueueSink` is a bounded, thread-safe in-process sink for
tests and embedded adapters. `send_frame()` copies one complete frame into the
queue, `pop_frame()` transfers one frame to a consumer, and `close()` rejects
future producer calls. Queue capacity failures are returned to the connection,
which keeps the current frame pending for retry.

`close()` is linearized by the same queue mutex as `send_frame()`. A submission
that acquires the mutex first is accepted and remains available for the
consumer after close. A submission that observes `closed_` is rejected with
`INVALID_STATE`. Closing does not discard accepted frames, so the consumer can
drain them before an empty pop reports `CLOSED`.

If a queue is closed while a connection is synchronizing, `send_next()` returns
`INVALID_STATE` with `RETRY_SAME_FRAME` and leaves the connection's frame
cursor unchanged. The caller can drain the closed queue's accepted frames and
retry the same connection against a replacement sink. A successful replacement
sink delivery advances the cursor normally.

When a bounded queue rejects a frame because it is full, the connection reports
`RETRY_SAME_FRAME`, increments its retry counter, and leaves the frame pending.
After a consumer removes an earlier frame, the same `send_next()` call can be
retried and the connection advances in order.

The queue accepts a zero-byte frame when its frame capacity has room. The null
byte pointer is valid for this case, the frame still consumes one frame slot,
and it contributes zero to the byte limit. Zero-byte frames keep FIFO order and
can be drained after close before the queue reports `CLOSED`.

The queue serializes producer and consumer calls with its own mutex. It keeps
FIFO order and updates pending frame and byte counts while frames are copied in
and removed. It does not block a consumer waiting for data. A consumer can
retry `EMPTY` or use another event mechanism supplied by its adapter.

The diagnostic `pop_frame()` overload distinguishes `FRAME`, `EMPTY`, and
`CLOSED`. An empty open queue and an empty closed queue both return
`INVALID_STATE`, while the status explains whether a consumer should wait or
tear down its connection. A failed pop leaves the caller's frame unchanged.
The queue status types are declared before `ObservationTransportQueueSink` in
the public header so C++11 callers can name them without relying on an
elaborated forward declaration.

The public header is self-contained. A translation unit can include only
`<view_ferry/observation_transport.hpp>` and use its observation, session,
wire, batch, queue, and connection declarations.
The C++11 toolchain includes a small executable that constructs a batch and
queue through this include and runs the basic queue transfer.

After an acknowledgement, `make_resume_hello()` creates a session hello from
the connection window and highest acknowledged revision. A new publisher can
use this hello to request only later changes. A connection that has not selected
a window cannot create a resume hello.

`acknowledge()` accepts the current acknowledgement again, advances it only to
a revision from a frame already handed to the sink in this batch, and rejects a
revision that was never delivered. A lower revision after a newer acknowledgement
remains an invalid state transition.

The overload that takes `ObservationTransportAcknowledgeResult` reports the
error, the resulting acknowledgement cursor, and whether this call advanced the
cursor. Repeating the current acknowledgement succeeds with `advanced == false`.

The diagnostic overload of `send_next()` returns an
`ObservationTransportSendResult`. `DELIVERED` means one frame advanced while
more remain, `COMPLETE` means the batch is live, `RETRY_SAME_FRAME` means the
sink failed and the current frame remains pending, and `RECONNECT_REQUIRED`
means the connection is new or closed. The result includes the pending frame
count and preserves the existing `ErrorCode` return for callers that only need
the error contract.

`ObservationTransportPublisher` is the current in-memory host adapter. It takes
an `ObservationHost` and a viewer hello, captures a host snapshot, applies the
session decision, and encodes the selected snapshot or retained changes into a
batch. When preparing changes it uses one host-locked operation to obtain the
current snapshot and history together. The resulting batch therefore remains
internally consistent while the host continues to accept changes. The publisher
does not apply access filtering or execute actions. Those decisions remain
explicit session-layer steps around the publisher.

Publisher failures leave the caller's batch and decision objects unchanged.
This includes an invalid host handoff, a failed change collection, an encoding
failure, and allocation failure. A structured `REJECTED` session decision is a
successful preparation with a replacement diagnostic batch, so it is distinct
from an error return.

The publisher rejects a change batch larger than 1,024 frames or 64 MiB of
complete frame bytes before returning it. This keeps the publisher's pending
batch within the same bound enforced by `ObservationTransportConnection`.

`observation_transport_summarize_batch()` reports the frame count, complete
frame bytes, and whether both limits are satisfied. It does not decode frames
or expose connection state, so a caller can perform a cheap admission check
before calling `begin()`.

`observation_transport_validate_batch()` adds the first metadata-level reason
for rejection, such as a missing window, an unsupported decision, an exceeded
frame limit, or an invalid snapshot count. It does not validate wire headers,
frame kinds, windows, or revision order. `begin()` still performs those checks.

`begin()` accepts at most 1,024 frames and 64 MiB of complete frame bytes. It
checks this bound before copying or decoding frames, giving a producer a
bounded `INVALID_ARGUMENT` result instead of an unbounded connection buffer.

`metrics()` exposes connection-local counters for delivered frames and bytes,
retry attempts, and rejected batches. These counters are observations of this
delivery object. They are not network-throughput claims and exclude transport
overhead.
