<!-- SPDX-License-Identifier: Apache-2.0 -->

# Observation transport timing fixture

**English** · [简体中文](zh/observation_transport.md)

This fixture measures the current in-process observation publisher and delivery
seam. It keeps five cases separate so a future socket or pipe implementation
can replace the sink without mixing connection setup with steady-state work.

The cases are initial snapshot connection, 1,000 live idle calls, one property
edit, 32 sequential progress updates, and reconnecting for the newest retained
change. Each case includes host preparation, batch validation, connection setup,
and queue delivery where a frame exists. The idle case measures only repeated
`send_next()` calls on an already live connection.

The executable is
[`source/observation/test/transport_measurements.cpp`](../../source/observation/test/transport_measurements.cpp)
and runs as `observation.transport_measurements`. It prints elapsed
microseconds without asserting a performance threshold. Values are environment
samples, not network throughput or latency claims.

Run it directly after building a preset.

```powershell
& .\build\debug\source\observation\vf_observation_transport_measurements_test.exe
```

The measurement records should be updated when the fixture or build machine
changes. The current run is intentionally kept as console output so later
transport implementations can report the same five labels.

One Windows Debug sample from the current fixture reported the following.

| Case | Elapsed microseconds | Frames |
| --- | ---: | ---: |
| Initial connection | 13 | 1 |
| 1,000 idle calls | 5 | n/a |
| One-line edit | 4 | 1 |
| 32 progress updates | 131 | n/a |
| Reconnection | 2 | 1 |

These values are a single local run and should not be used as a performance
claim.
