# Observation payload measurements

**English** · [简体中文](zh/observation_payloads.md)

These are logical-content measurements for the current in-process observation model. They are a baseline for choosing a future wire representation. They do not describe a committed serialization format.

## Accounting model

The temporary accounting model uses fixed-width `uint64` values for identities and revisions, a one-byte change kind, and a four-byte byte-length prefix for every UTF-8 string. A snapshot includes its window identity, revision, control count, control identities, parent identities, type strings, property counts, and property name/value strings. A property change includes its revision, kind, identity, property name, and value. An action change includes its revision, kind, identity, and action string.

The counts exclude transport framing, compression, encryption, checksums, and protocol version fields. They are useful for comparing state shapes before selecting an encoding.

## Baseline

The baseline is one `button` control with the initial properties `x=0`, `y=0`, `width=1`, `height=1`, `visible=true`, `enabled=true`, and `text=Save`.

| Logical payload | Bytes |
| --- | ---: |
| Snapshot with one button | 153 |
| One property change `text=Save now` | 37 |
| One action change `click` | 26 |

The executable [`source/observation/test/payload_sizes.cpp`](../../source/observation/test/payload_sizes.cpp) calculates and asserts these logical values in both Debug and Release test suites. They remain a shape comparison and are separate from the wire measurements below.

## Deterministic wire fixture

The first wire fixture uses one `button` control with one `text=Save` property. It then changes that property to `Save now`. The encoder reports the payload separately from the complete version 1 frame, which adds the fixed 28-byte observation header.

| Encoded item | Payload bytes | Complete frame bytes |
| --- | ---: | ---: |
| Minimal snapshot | 50 | 78 |
| One property change `text=Save now` | 29 | 57 |

The fixture is [`source/observation/test/bandwidth_fixture.cpp`](../../source/observation/test/bandwidth_fixture.cpp) and runs as `observation.bandwidth_fixture` in every build preset. These numbers include the ViewFerry wire header in the frame column. They exclude transport framing, compression, encryption, checksums, connection handshakes, and any network implementation overhead.

The same fixture applies eight equal-length updates, `text=State 00` through `text=State 07`, and re-encodes every change. Each update remains 29 payload bytes and 57 complete frame bytes. The sequence totals 232 payload bytes and 456 complete frame bytes. This is a byte-count regression for a change stream, not a throughput measurement.

The fixture also exercises a subscription handoff. It calls `subscribe()` at the `text=Save` baseline, applies three equal-length updates, calls `changes_since(cursor)`, and encodes the returned records. The handoff contains one 50-byte snapshot payload and three 29-byte change payloads, for 137 payload bytes. Complete ViewFerry frames total 249 bytes, made from 78 snapshot bytes and 171 change bytes.

The session decision fixture then selects `CHANGES` when the retained history covers the cursor, measuring 87 payload bytes and 171 complete-frame bytes for the three changes. When the retained-history boundary is moved past that cursor, it selects `SNAPSHOT`. The current text is `State 02`, so that fresh snapshot measures 54 payload bytes and 82 complete-frame bytes. The complete reconnect totals are 141 payload bytes and 253 frame bytes. Both branches are reported with the same byte vocabulary.

The fixture also checks the exact retained-history boundary, unsupported protocol version, and unavailable window. These decisions are asserted without encoding a frame, so rejected or boundary-only cases do not alter the valid byte totals.
