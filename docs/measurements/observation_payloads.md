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

The executable [`source/observation/test/payload_sizes.cpp`](../source/observation/test/payload_sizes.cpp) calculates and asserts these values in both Debug and Release test suites. Future transport work must measure the encoded payload and actual traffic separately.
