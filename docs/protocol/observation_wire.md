# Observation wire envelope

**English** · [简体中文](zh/observation_wire.md)

This document defines the first wire envelope for ViewFerry observation data. It is a protocol boundary for a later transport implementation. The in-process `ObservationHost` and `ObservationReplica` remain the source of logical behavior.

## Frame header

Every frame starts with the following little-endian header.

| Field | Width | Value |
| --- | ---: | --- |
| Magic | 4 bytes | ASCII `VFOB` |
| Version | 2 bytes | `1` |
| Kind | 1 byte | `SNAPSHOT` `1`, `CHANGE` `2` |
| Flags | 1 byte | Reserved, must be zero in version 1 |
| Payload length | 4 bytes | UTF-8 payload byte count |
| Window identity | 8 bytes | Logical window identity |
| Revision | 8 bytes | Snapshot revision or change revision |

The fixed header is 28 bytes. A receiver rejects an invalid magic value, an unsupported version, non-zero reserved flags, or a payload length above the configured limit. The initial default limit is 16 MiB per frame. A receiver reads exactly the declared payload length before interpreting the next frame.

## Payload values

Unsigned integers use little-endian encoding. UTF-8 strings use a four-byte byte-length prefix followed by exactly that many bytes. String lengths are measured in bytes rather than Unicode code points.

A snapshot payload contains a four-byte control count. Each control contains its identity, parent identity, type string, a four-byte property count, and each property name/value pair. A change payload contains the change kind and identity. An `ADD` includes parent identity and type. A `PROPERTY` includes a property name and value. An `ACTION` includes an action string. A `REMOVE` has no additional fields. The frame header's window identity is copied into the decoded change record.

The frame header carries the revision for ordering. A client applies a snapshot at its stated revision, then accepts only the next change revision. Repeated older revisions are ignored. A gap requires a fresh snapshot through the subscription handoff.

## Compatibility and security

Version 1 has no optional fields. Unknown frame kinds, malformed UTF-8, duplicate control identities, invalid parent relationships, and truncated payloads are rejected without changing the current replica state. The envelope contains logical identities and values only. It never contains screenshots, pointers, HWND values, device resources, or application callback data.

Compression, authentication, encryption, transport multiplexing, and session permissions remain transport-layer decisions. They must preserve frame boundaries and revision ordering.
