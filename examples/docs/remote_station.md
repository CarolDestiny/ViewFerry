# Task station

**English** · [简体中文](zh/remote_station.md)

Complete a task in either window or from an Agent. The host runs the button
callback and publishes the result. Each client draws the counter, progress bar
and the last 32 samples locally. The host keeps its permission switch private.

![Host, read-only viewer and controller on a private X11 display](../../docs/media/task_station.png)

## Run the local demonstration

The optional executable is `view_ferry_remote`. With an SDK that includes
it, run the following from the extracted SDK root. The helper uses Python 3.9+
and the OpenSSL 3 command line tool to generate temporary two-day certificates
for this run. On Windows it also looks for OpenSSL in Git for Windows.

```powershell
python share/ViewFerry/examples/remote/demo.py
```

On Linux use `python3` from an X11 session. The helper starts the host on
`127.0.0.1` using an available port. The viewer has disabled buttons. Try
**Complete task** in the host and in the controller. Uncheck **Allow remote
actions** and verify that local input continues while the controller loses
access. Closing a client leaves the host running. Close the host to end the demo.

## Build from source

The GUI and the public `ViewFerry::remote` page helpers have no OpenSSL
dependency. Only this optional example links OpenSSL 3. A test build also
needs Python and the OpenSSL executable. Use one build directory per
compiler and build configuration.

On Windows, from an x64 MSVC developer shell with vcpkg available, run
the following with `VCPKG_ROOT` pointing at the vcpkg checkout.

```powershell
& "$env:VCPKG_ROOT/vcpkg.exe" install openssl:x64-windows-static-md
cmake -S . -B build/remote -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DVIEW_FERRY_BUILD_REMOTE_DEMO=ON -DOPENSSL_USE_STATIC_LIBS=ON `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static-md `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build/remote
python examples/remote/demo.py --exe build/remote/view_ferry_remote.exe
```

On Ubuntu, install the [X11 prerequisites](../../docs/quick_start.md#linux-x11)
and `libssl-dev openssl python3`. Run the following in the repository.

```bash
cmake -S . -B build/remote -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DVIEW_FERRY_X11=ON -DVIEW_FERRY_BUILD_REMOTE_DEMO=ON \
  -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_EXTENSIONS=OFF
cmake --build build/remote
python3 examples/remote/demo.py --exe build/remote/view_ferry_remote
```

The CMake executable target is `view_ferry_remote_demo`. To rebuild the
example from an installed SDK, use `share/ViewFerry/examples` as the source
directory, supply `CMAKE_PREFIX_PATH` and enable the same remote option.
The [public channel API](../../source/remote/docs/README.md) works with other
authenticated transports.

## Use separate machines

Use a trusted test network. Choose a specific IPv4 address on the host
and use the same address in the certificate and on all clients. The
example defaults to loopback. It never requests a firewall change. The
following commands use `192.168.1.20` as an example address. Replace it
with the host address. `view_ferry_remote` denotes the program in `bin`.

1. On a trusted machine, generate fresh sample credentials in a new private directory.
2. Give each participant only its own directory using a trusted transfer.
   The `host` directory contains the three authorized public client certificates,
   the server certificate and private key, and the CA certificate. Each client
   receives the CA certificate and its own certificate and private key.
3. Run the first application command on the host, then the others on the
   corresponding clients. Adjust the directory paths after distribution.

```text
python share/ViewFerry/examples/remote/demo_certs.py demo-keys --address 192.168.1.20
view_ferry_remote host --address 192.168.1.20 --port 45401 --dir demo-keys/host
view_ferry_remote view --address 192.168.1.20 --port 45401 --dir demo-keys/viewer
view_ferry_remote control --address 192.168.1.20 --port 45401 --dir demo-keys/controller
view_ferry_remote session --address 192.168.1.20 --port 45401 --dir demo-keys/agent
```

A manually started host begins with remote actions paused. Check **Allow
remote actions** on the host or start it with `--allow-actions`. The program
loads the credential files at connection or startup. Replace the entire
demo credential set when it expires and restart the host. This sample has no
account service, revocation list, persistent receipt store or public relay.
It uses unencrypted key files. Keep those files out of repositories and
release archives. For real deployments, supply your own certificate lifecycle,
endpoint policy and access controls.

| Command | Default credential | Behavior |
|---|---|---|
| `host` | server | Owns the only application state and accepts up to eight simultaneous connections |
| `view` | viewer | Displays a read-only native replica |
| `control` | controller | Requests permitted clicks on **Complete task** and **Reset counter** |
| `watch` | agent | Prints a local JSON snapshot for each applied page, including heartbeats. `--pages N` stops after N pages |
| `query` | agent | Prints a filtered JSON snapshot with `click_targets` |
| `click --button "Complete task"` | agent | Requests one action and prints its receipt |
| `session` | agent | Reads one command per line and keeps the TLS connection open |

The host verifies the client certificate chain and matches the SHA-256
fingerprint of the leaf certificate to a local role. The client verifies
the server certificate chain and the configured IP address. The TLS adapter
uses [peer verification](https://docs.openssl.org/3.5/man3/SSL_CTX_set_verify/)
and [IP verification](https://docs.openssl.org/3.5/man3/X509_VERIFY_PARAM_set_flags/).
`--identity viewer|controller|agent` selects local files and cannot grant a
role. At most one observation subscription per identity is active at a time.
An observation stream and a command channel can run together.

## Agent input and recovery

In `session`, send `query`, `complete` or `reset` on separate lines. Read one JSON
line per command. `quit` or EOF ends the process. The Agent can complete a task
when authorized. Reset is reserved for the controller and local user.
A session reopens its command channel after the host's 30-second idle timeout.
An invocation with an unknown outcome is never automatically repeated.

The example uses the existing [VFRO/VFOB page format](../../docs/protocol/observation_read_only.md)
and [VFIA requests](../../docs/protocol/observation_interaction.md). Each TLS
record at the application boundary carries a 4-byte little-endian length
followed by one message. To allocate a unique number across CLI processes,
the example sends `VFSQ` followed by `01 00 00 00` before a new invocation.
The host replies with that prefix and a nonzero little-endian 64-bit number.
The next invocation on this channel must use that number. VFIA addresses a
fresh station instance, while VFRO uses the source window and its confirmed
session cursor. Never substitute an observation ID for the VFIA window from
a query. A lost reply triggers only a receipt lookup. Check the shared state
before making a fresh decision on `unknown`, `stale` or `unavailable`.

A spectator reconnects from its last applied cursor or accepts a fresh
snapshot. An unknown chart type becomes a placeholder. A registered painter
receives filtered `data.*` fields and executes only locally installed code.
The [activity example](../remote/activity.cpp) replaces one of 32 slots per
action. The host never sends a screenshot or a drawing program.

[Integration tests](../test/remote_station.cpp) · [Measurements](../../docs/measurements/remote_station.md)
