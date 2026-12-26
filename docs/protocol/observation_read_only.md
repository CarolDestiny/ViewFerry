# Read-only synchronization over a local pipe

**English** · [简体中文](zh/observation_read_only.md)

The [host](../../examples/read_only/host.cpp) owns the window, application
callbacks and sharing policy. The [viewer](../../examples/read_only/viewer.cpp)
is a separate executable. It reconstructs a filtered control tree with
[ObservationView](../../source/observation_view/docs/README.md). Only the host
can change shared state. This profile has no viewer action message.

## Version 1 records

Use the [public codec](../../source/observation/include/view_ferry/observation_read_only.hpp)
and the existing [VFOB state format](observation_wire.md). One pipe message
contains exactly one record. All integers are unsigned and little-endian.
Each record has a four-byte length prefix counting the following bytes only.
The limit is 16 MiB plus the 28-byte VFOB header. Zero length is invalid.

| Offset | Size | VFRO control header |
| ---: | ---: | --- |
| 0 | 4 | ASCII `VFRO` |
| 4 | 2 | Version 1 |
| 6 | 1 | Kind below |
| 7 | 1 | Reserved, zero |
| 8 | 8 | Session identity |
| 16 | 8 | Window identity |
| 24 | 8 | Revision |

| Kind | Sender | Payload and meaning |
| --- | --- | --- |
| 1 HELLO | Viewer | Previous confirmed cursor or three zeros. Append requested window (8 bytes, zero for host choice), type count (1 byte), then each name as byte length (1 byte) and ASCII bytes. Up to 64 unique names of 1–63 bytes, values 33–126. |
| 2 SNAPSHOT | Host | Append client width and height (2 bytes each, both zero for local sizing). One VFOB snapshot follows at the specified revision. |
| 3 CHANGES | Host | Send VFOB changes from the confirmed revision plus one through the advertised revision. Equal revisions mean an empty batch. |
| 4 APPLIED | Viewer | Echo the session, window and revision after applying the complete batch, or to acknowledge FINISH. |
| 5 RESYNC | Viewer | Echo the failed offer on a revision gap. Discard the connection and request a fresh snapshot. |
| 6 FINISH | Host | End at the last confirmed cursor. Wait for APPLIED and viewer exit. |
| 7–9 | Host | Reject an unsupported version, unavailable window or invalid revision respectively. No state frames follow. |

Only HELLO and SNAPSHOT have a payload. The first host offer is also the
welcome. A nonzero session identifies one connection. The window must stay
constant within it. The caller checks the active session, direction and
matching reply cursor. Unknown kinds, extra bytes, invalid flags and invalid
field combinations fail decoding. A structurally valid HELLO can carry a
different version to allow an explicit version rejection.

## Applying state and reconnecting

1. Call `observation_read_only_request` with the HELLO and previous APPLIED
   record. Keep confirmations per viewer, host instance and sharing policy.
   Pass a default confirmation on a restart or policy change. A cursor
   mismatch requests a snapshot. Capabilities affect rendering only.
2. Call `MainWindows::observation_prepare_page` with the request and an explicit
   policy. The window thread prepares the filtered batch. The caller performs
   all pipe I/O after this method returns. Map the decision with
   `observation_read_only_offer`. The demo reads the host client size
   separately and requests a snapshot on resize, even at the same revision.
3. Initialize the viewer's `ObservationSnapshot::window` to `OBSERVATION_ROOT`.
   Use `observation_read_only_apply` for a complete batch. Each change must
   name the same window and the exact next revision. Stage all changes before
   replacing the last complete state. Reject a batch over 1,024 frames or
   64 MiB of VFOB data. Keep the previous state on any validation failure.
   Apply the result to native controls before acknowledging. Acknowledgement
   covers control state, with no claim about display presentation.
4. On a gap, discard the incomplete batch, send RESYNC and reconnect without a
   cursor. On a broken pipe retain the last applied cursor for HELLO. The host
   creates a new session and resumes only from a matching confirmation. The
   host announces only the current page's final revision. Keep the original
   end locally until all pages are acknowledged, including across a
   confirmed reconnect. A missing confirmation or changed window size
   resets the range. The sample retries an invalid delta once as a snapshot.
   On a quiet connection it sends an empty offer after two seconds. A hidden
   revision also causes a filtered snapshot, preserving source numbering.

The Windows [pipe endpoint](../../source/observation/include/view_ferry/observation_pipe.hpp)
uses `listen` then `accept` on the host and `connect` on the viewer. Use a
local name of 1–64 ASCII letters, digits, dots, hyphens or underscores.
`send` and `receive` transfer whole messages. Each endpoint serializes its
calls. A finite millisecond deadline applies per operation. An incomplete
transfer closes the endpoint. `close` waits for the current call. Destroy
objects only after callers return. The demo uses 5,000 ms deadlines, rejects
remote clients, checks both process IDs and launches the adjacent viewer.
Use trusted local processes. PID checks do not provide network authentication
or encryption. The retained host history is still unbounded.

| Result | Meaning |
| --- | --- |
| `SUCCESS` | Operation completed. A session decision may still be REJECTED. |
| `INVALID_ARGUMENT` | Malformed record, invalid name, unsupported field combination or size limit. |
| `INVALID_STATE` | Invalid endpoint state or discontinuous replica updates. |
| `OUT_OF_MEMORY` | A reported allocation failure. |
| `WINDOW_OPERATION_FAILED` | Local Windows pipe I/O failed or timed out. |

Codec results and receive buffers change only on success. See the
[reproducible pipe measurements](../measurements/r7_read_only.md) and
[session policy](observation_session.md).
