# R7 local pipe measurements

**English** · [简体中文](zh/r7_read_only.md)

Changing only a two-digit progress value used **92 bytes from host to viewer
and 36 bytes back**. Five runs of 100 acknowledged updates produced the same
byte counts. These figures cover a Windows named pipe in one machine. They
exclude kernel overhead, remote networking, display composition and scanout.

## Reproduce

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_read_only_demo
1..5 | ForEach-Object {
    & .\build\release\view_ferry_read_only_demo.exe --smoke
    if ($LASTEXITCODE) { throw "Run $_ failed" }
}
```

At commit `93b8a8c` the check ran on Windows 11 build 26300, Intel Core
i9-14900HX, GCC 16.2 x64, Release. A private inactive desktop kept input on
the user's desktop. Both native windows stayed hidden. The test uses explicit
client coordinates, starting at 520 × 370. Physical monitor DPI and on-screen
frame rate were outside this test. Each run created a new process pair and
one local connection, applied the initial snapshot and measured a short idle
interval. The same warmed connection then carried 100 serialized updates with
no added delay. Recovery checks ran afterwards.

## Byte accounting

The [example link](../../examples/read_only/link.hpp) counts each completed
pipe message and its four-byte length. The [test](../../examples/read_only/smoke.cpp)
asserts the measured sizes after each round trip. The [protocol](../protocol/observation_read_only.md)
uses a separate batch announcement and acknowledgement.

| Transfer | Bytes | What was counted |
| --- | ---: | --- |
| Initial state to viewer | 973 | 36-byte offer and 929-byte snapshot, two prefixes |
| Initial traffic to host | 117 | 73-byte HELLO with four types and 32-byte APPLIED, two prefixes |
| Single field payload | 24 | Kind 1, identity 8, lengths 8, `value` 5, digits 2 |
| State frame | 52 | 28-byte VFOB header plus that payload |
| One update to viewer | 92 | 32-byte offer and 52-byte frame, two prefixes |
| One acknowledgement | 36 | 32-byte APPLIED and one prefix |
| 100 updates both ways | 12,800 | 9,200 outbound and 3,600 inbound |

Seven controls were attached. Six were shared, including one unknown type.
The private label and the `enabled` field were excluded before encoding.
Each short idle interval recorded zero bytes. In the interactive loop an
empty offer and acknowledgement cost 72 bytes after two seconds of silence.
A snapshot after resize or a hidden revision has a different cost.

## Latency

Each sample begins before encoding the batch announcement, after preparing
the state frames. It ends on receipt and validation of APPLIED. The viewer
decodes the batch, updates native controls, and reads them back for the
smoke check. The elapsed column includes host mutations and preparation too.
P50 and P95 are the 50th and 95th sorted observations within each run.

| Run | Idle (ms) | 100 updates (ms) | P50 (µs) | P95 (µs) |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 252.7 | 30.428 | 150.5 | 235.5 |
| 2 | 257.5 | 23.479 | 90.1 | 276.4 |
| 3 | 263.5 | 13.527 | 60.6 | 114.1 |
| 4 | 252.7 | 28.267 | 137.4 | 261.9 |
| 5 | 257.6 | 13.272 | 60.8 | 106.2 |

Each run withheld the first of two changes. The viewer retained its prior
state, requested a snapshot and applied both new values. A separate broken
pipe resumed with two offline changes. Updating the private label forced
a filtered snapshot. A resize to 582 × 408 propagated without incrementing
the control revision. All five runs ended at revision 165.
