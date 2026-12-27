# Task station verification

**English** · [简体中文](zh/remote_station.md)

[Run the station](../../examples/docs/remote_station.md) · [Page API](../../source/remote/docs/README.md) · [Host authorization](../protocol/observation_interaction.md)

The host owns the counter. In the interactive test a local click, a click
in the controller's replica and an Agent command produced counts 1, 2 and 3
with the corresponding sources. The read-only window stayed disabled.
Turning off access blocked new invocations and receipt lookups while local
input continued. The same control window recovered after a dropped connection.
The Windows test used targeted messages on a private desktop.

## Reproduce the tests

Configure with `VIEW_FERRY_BUILD_REMOTE_DEMO=ON`. On Linux also enable
`VIEW_FERRY_X11`. Run the following on a Windows test desktop or in a private
Xvfb session. `remote.station` prints per-connection measurements.
`remote.demo` starts the actual host and both native replicas. Neither test
needs credentials from the user.

```text
ctest --test-dir build/remote -R "^remote[.]" --no-tests=error --output-on-failure
ctest --test-dir build/remote -R "^remote[.]station$" -V
```

- [Station](../../examples/test/remote_station.cpp) checks two observers, both
  roles, an unlisted certificate from the trusted CA, a missed reply, a repeated
  request, stale clicks, withdrawal of access and a restarted host.
- [TLS](../../examples/test/remote_tls.cpp) covers the IP address, client
  certificates, record size, partial input, timeouts, buffered input and
  writing after a peer has left.
- [Stream](../../examples/test/remote_stream.cpp) checks paging, lost
  acknowledgements, resynchronization and a native window closing before the
  listener notices. [Viewer tests](../../source/observation_view/test/painter.cpp)
  cover missing painters, field validation and repainting.
- Windows 11 and Ubuntu 26.04 under WSL 2 each served as the host for the
  other's client. In both directions, the initial revision was 118 and
  changes reached 122 and 126. Agent reset was denied and controller reset
  succeeded. This used loopback on one computer. Physical device-to-device
  latency and network loss remain unmeasured.

## Observation traffic

The Windows x64 Release probe used MSVC 19.51 and OpenSSL 3.6.3. The host
used a 452 × 370 client area. Each of the eight shared controls contributes
to the initial state. The chart holds 32 values. One task changes exactly one
slot, `data.s1` to `33:49` on the first update. The rest of the line is
reconstructed from the retained samples. A client without this painter uses
a placeholder and can still follow every revision.

| Event | Application records to viewer / host | TLS bytes to viewer / host |
|---|---:|---:|
| First state with actions paused | 2,024 / 117 | 4,476 / 2,684 |
| First completed task | 285 / 36 | 505 / 80 |
| Idle heartbeat after about 2 s | 36 / 36 | 80 / 80 |
| Resume after another task | 280 / 117 | 2,864 / 2,684 |

These are one observer's deltas, including the four-byte record prefixes.
The first and resumed connections include their TLS handshakes. Certificate
encoding can change the totals slightly. The TLS counts measure successful
socket reads and writes. They exclude TCP/IP headers and retransmissions.
The host checks for new state approximately every 33 ms. At rest it sends
a cursor and no image or data frame. The Agent's `watch` output expands the
local replica to JSON after each page.

### Capability list cost

The table above used the original four built-ins. After adding nine
[form and container types](../../source/observation_view/docs/README.md), the
Ubuntu x86-64 Release station probe under Xvfb measured 206 framed bytes
to the host on connection and resumption, up from 117. The observer still
received 2,024 bytes on first sync and 280 on resumption. The single-task
update stayed at 285 / 36 framed bytes and 505 / 80 TLS bytes. The idle
heartbeat stayed at 36 / 36 framed bytes and 80 / 80 TLS bytes. The larger
list is sent only when negotiating a connection.

## Command traffic

Three paired trials ran 20 actions each, alternating the order of the two
modes. Each trial started a hidden loopback host with `--allow-actions`
and a viewer using `watch --identity viewer`. The controller invoked
**Complete task** once per process or sent `complete` lines to one
`session` process. The probe waited for the matching watch revision before
the next command. Both modes produced the same chart and final revision
198. A loopback relay counted opaque TLS bytes in both directions, including
open and close. Observation traffic was measured separately.

| Command-channel measurement | One process per action | Persistent session |
|---|---:|---:|
| Confirmed actions | 60 | 60 |
| TLS handshakes | 60 | 3 |
| Bidirectional TLS bytes | 439,227 | 161,638 |
| Median time per 20 commands | 1,717 ms | 972 ms |
| Median to receipt / p95 | 63.99 / 80.57 ms | 0.73 / 4.74 ms |
| Median to matching watch data / p95 | 92.46 / 94.40 ms | 46.29 / 49.37 ms |

The persistent session used 63.2% fewer TLS bytes on the command channel.
Its first receipt took 61–69 ms, including process launch and the handshake.
Each command still queries current grants. After 30 s of inactivity the
session opened one fresh connection and advanced the count once. Timing
ends at the corresponding JSON line. It includes application scheduling
and loopback forwarding and does not measure monitor presentation.

## Direct2D and process resources

Three runs of the same station on Windows 11 build 26300, Intel Core
i9-14900HX, used a private desktop and an MSVC x64 Release build. The two
builds used `d8b48ab` with and without the factory change in `f7ba5d8`.
The only implementation differences were the control backend, its two
Direct2D painters and the owning window's teardown. Each phase lasted
about four seconds. Each build completed 18 remote actions across the
three runs. Values are medians of per-run medians, in MiB. Each column
shows private bytes followed by working set.

| Host phase | Factory per child | Factory per window thread |
|---|---:|---:|
| Visible, no subscribers | 192.70 / 204.98 | 41.39 / 63.37 |
| One viewer | 192.94 / 205.99 | 41.36 / 64.04 |
| Viewer and controller | 193.18 / 206.23 | 41.58 / 64.27 |
| Clicks and an additional watcher | 194.03 / 207.15 | 42.61 / 65.06 |
| All clients gone | 193.52 / 206.74 | 42.51 / 65.00 |

Idle private bytes fell 78.5% on this machine. Idle handle count fell from
706 to 494 with 19 threads in both samples. Each child keeps its own render
target. [Recovery tests](../../source/control/test/d2d_factory.cpp) cover
DPI resets, target recreation and moving a control to another window.
In the eight-child stress scene, repeated detach/attach on one live thread
held at 242 handles over four cycles. Recreating the entire top-level
window instead retained two additional Event handles per cycle over the
same short run. Process memory alone cannot identify graphics driver
allocations or measure video memory. Use the [display check](../../toolchain/display_check/README.md)
for pointer and frame timing evidence.

### Reopening Windows top-level windows

We also measured a process that creates, paints and destroys one top-level
window 64 times. A standalone hardware Direct2D probe without ViewFerry
retained one Event per new factory for rectangles and two for rectangles
plus text on this system. Removing a duplicate Label background fill in
`707f3f6` reduced the final Event count for one Label from 146 to 82. It
did not change the count for the mixed case.

A Release consumer compared ordinary construction and an explicit
[resource group](../../source/main_windows/docs/README.md#d2d1windowresources)
in `6e4af64`. Each row is the median of three processes. Event counts are
process-wide. The private byte figures in MiB were taken after the last
window closed. The last column follows `reset()` when using a group.

| Scene | Construction | Events, cycles 1 → 64 | Private MiB | Final Events / private MiB |
|---|---|---:|---:|---:|
| One Label | Default | 19 → 82 | 17.16 | 82 / 17.16 |
| One Label | Group | 38 → 38 | 35.26 | 19 / 16.04 |
| Eight controls | Default | 20 → 146 | 20.89 | 146 / 20.89 |
| Eight controls | Group | 48 → 48 | 37.68 | 20 / 18.19 |

The group held about 17–18 MiB more while idle and eliminated growth over
these cycles. Independent windows still completed draws while another
application callback paused inside its draw session. Driver stalls,
longer runs and physical presentation need separate measurements.

### Relocated packages and input tests

At `2770762` both extracted binaries took turns hosting the station between
Windows and WSL on one machine. Both directions denied a viewer action,
reported revisions 118, 122 and 126 and completed the controller reset.
A second computer is still needed for an independent network test.

MSVC 19.51 with Ninja linked all examples under a short Chinese path.
A longer path triggered `LNK1181` for Gallery and the download manager
when non-ASCII library names went through a linker response file. With
the same extracted files under the long path, the Visual Studio generator
passed all ten example checks. Use that generator or a short ASCII SDK
prefix if the linker misreads a library path.

The native ComboBox test occasionally saw the first Down key removed
from the queue without a highlight change. Waiting for menu idle did not
reliably prevent this. The test now identifies the failed stage and keeps
its original 1,800 ms limit. A private Windows desktop can still produce
audible system notifications. Run repeated native menu checks on a
dedicated CI runner away from the interactive session.

## Review and remaining checks

The first review compared `d0495da` through `cd4cbc0`. The implementation
and tests linked above include the follow-up fixes.

### Standards

The review found six groups of convention issues and two maintainability
concerns. The execution path held a mutex while waiting on UI work and
allocated a string inside a non-throwing grant update. A live permission
switch now replaces this path. The display handle uses RAII, the ComboBox
test uses protected callbacks and the native timing adapter stays separate
from the public SDK build. Other fixes cover local allocation handling,
channel documentation and test macro prefixes. Button and CheckBox now
share press cancellation. The three-state permission handoff was removed.

### Spec

The review found four gaps. Two distinct clicks on one revision could receive
the same receipt. The new request-number exchange separates the operations.
A late permission update could authorize a queued action. The window checks
the live switch before admission. The other two findings concern physical
device-to-device testing and display testing with real capture and different
DPI settings. Both still require the relevant hardware.

### Additional regressions

- A native close could leave `watch` retrying after an orderly shutdown. The publisher now ends at the last confirmed cursor. Six external
  failures became six passes with the same nine-second limit.
- A failed socket write was reported as a zero-length success. A one-byte
  reply to an already closed client reproduced a Debug assertion in OpenSSL.
  The adapter reports a negative write failure and preserves the record
  counters. Debug TLS and station tests then passed seven consecutive runs.
- An initial focus request could take capture away between button down and
  release. `focus_if_unset()` keeps the child that already received input.
  The manager and popup tests both passed four early-press runs.
- Four Linux LeakSanitizer cases reported allocations from Fontconfig or
  Pango. Standalone font-library probes reproduced the retained allocations.
  The amounts stayed level over 1, 64 and 512 batches. The tests keep leak
  detection enabled and the library leaves process-wide caches alone.
