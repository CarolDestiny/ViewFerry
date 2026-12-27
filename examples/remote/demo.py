# SPDX-License-Identifier: Apache-2.0
"""Run the ViewFerry task station and its replicas on one desktop."""

import argparse
from contextlib import contextmanager
import ctypes
from ctypes.util import find_library
import json
import os
from pathlib import Path
from queue import Empty, Queue
import signal
import subprocess
import sys
import tempfile
from threading import Thread
from time import monotonic

# Running from an installed example directory may require read-only access.
sys.dont_write_bytecode = True
from demo_certs import generate, openssl_path

LOOPBACK = "127.0.0.1"
CREATE_FLAGS = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0


def executable_path():
    script = Path(__file__).resolve()
    name = "view_ferry_remote.exe" if os.name == "nt" else "view_ferry_remote"
    prefix = script.parents[4] if len(script.parents) > 4 else script.parent
    return prefix / "bin" / name


def desktop_size():
    if os.name == "nt":
        return (ctypes.windll.user32.GetSystemMetrics(0),
                ctypes.windll.user32.GetSystemMetrics(1))
    library = find_library("X11")
    if library:
        x11 = ctypes.CDLL(library)
        x11.XOpenDisplay.argtypes = (ctypes.c_char_p,)
        x11.XOpenDisplay.restype = ctypes.c_void_p
        x11.XCloseDisplay.argtypes = (ctypes.c_void_p,)
        display = x11.XOpenDisplay(None)
        if display:
            try:
                x11.XDefaultScreen.argtypes = (ctypes.c_void_p,)
                screen = x11.XDefaultScreen(display)
                for size in (x11.XDisplayWidth, x11.XDisplayHeight):
                    size.argtypes = (ctypes.c_void_p, ctypes.c_int)
                return (x11.XDisplayWidth(display, screen),
                        x11.XDisplayHeight(display, screen))
            finally:
                x11.XCloseDisplay(display)
    return 1024, 768


def window_positions():
    width, height = desktop_size()
    # Include margins for native borders and title bars.
    frame_width, frame_height = 467, 411
    columns = max(1, min(3, width // frame_width))
    rows = (3 + columns - 1) // columns
    row_spacing = min(frame_height, max(28, (height - frame_height - 24) //
                                        max(1, rows - 1)))
    return [(8 + index % columns * frame_width,
             12 + index // columns * row_spacing) for index in range(3)]


def time_left(deadline, limit):
    return max(0.0, min(limit, deadline - monotonic()))


@contextmanager
def children():
    running = []
    try:
        yield running
    finally:
        # In the normal path every process already exited via the host.
        # On interruption or error, stop the remaining children before PKI cleanup.
        old_handlers = {sig: signal.signal(sig, signal.SIG_IGN)
                        for sig in (signal.SIGINT, signal.SIGTERM)}
        try:
            for process in reversed(running):
                if process.poll() is None:
                    process.terminate()
            end = monotonic() + 1
            for process in reversed(running):
                try:
                    process.wait(timeout=time_left(end, 1))
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
                if process.stdout:
                    process.stdout.close()
        finally:
            for sig, handler in old_handlers.items():
                signal.signal(sig, handler)


def read_port(host, deadline):
    response = Queue(maxsize=1)
    reader = Thread(target=lambda: response.put(host.stdout.readline()), daemon=True)
    reader.start()
    try:
        line = response.get(timeout=time_left(deadline, 5))
    except Empty:
        raise RuntimeError("The host did not announce its port.") from None
    if not line:
        raise RuntimeError(f"The host stopped at startup (exit {host.poll()}).")
    ready = json.loads(line)
    port = ready.get("port")
    if ready.get("status") != "listening" or type(port) is not int or not 1 <= port <= 65535:
        raise RuntimeError("The host did not announce a valid listening port.")
    return port


def counter(snapshot):
    for control in snapshot.get("controls", []):
        if control.get("type") == "label":
            label = control.get("properties", {}).get("text", "")
            if " completed    /    " in label:
                return " / ".join(label.split("    /    ", 1))
    return "counter unavailable"


def show_agent(exe_args, deadline, smoke):
    result = subprocess.run(
        exe_args, input="query\ncomplete\nreset\nquery\nquit\n", text=True,
        encoding="utf-8", capture_output=True, creationflags=CREATE_FLAGS,
        timeout=time_left(deadline, 6),
    )
    if result.returncode:
        raise RuntimeError(f"Agent session exited {result.returncode}. {result.stderr.strip()}")
    replies = [json.loads(line) for line in result.stdout.splitlines()]
    if len(replies) != 4:
        raise RuntimeError("The Agent session returned an incomplete response.")
    before, complete, reset, after = replies
    print(f"Agent reads {counter(before)}", flush=True)
    print(f"Agent tries Complete task: {complete.get('status')}", flush=True)
    print(f"Agent tries Reset counter: {reset.get('status')}", flush=True)
    print(f"Agent reads {counter(after)}", flush=True)
    if smoke and ([reply.get("status") for reply in replies] !=
                  ["snapshot", "applied", "denied", "snapshot"] or
                  counter(before) != "0 completed / Ready" or
                  counter(after) != "1 completed / Agent"):
        raise RuntimeError("The Agent action, permission, or counter check failed.")


def demo(executable, smoke):
    deadline = monotonic() + 15 if smoke else float("inf")
    with tempfile.TemporaryDirectory(prefix="viewferry-demo-") as temp, children() as running:
        credentials = Path(temp) / "certificates"
        generate(credentials, LOOPBACK, openssl_path())

        def command(operation, role, port, *options):
            return [str(executable), operation, "--dir", str(credentials / role),
                    "--address", LOOPBACK, "--port", str(port), *options]

        def start(operation, role, port, position, *options, stdout=None):
            x, y = position
            process = subprocess.Popen(
                command(operation, role, port, "--at", str(x), str(y), *options),
                stdin=subprocess.DEVNULL, stdout=stdout, text=True, encoding="utf-8",
                creationflags=CREATE_FLAGS,
            )
            running.append(process)
            return process

        host_at, view_at, control_at = window_positions()
        duration = ("--seconds", "7") if smoke else ()
        host = start("host", "host", 0, host_at, "--allow-actions", *duration,
                     stdout=subprocess.PIPE)
        port = read_port(host, deadline)
        viewer = start("view", "viewer", port, view_at, stdout=subprocess.DEVNULL)
        controller = start("control", "controller", port, control_at,
                           stdout=subprocess.DEVNULL)
        clients = (("Viewer", viewer), ("Controller", controller))
        print(f"Task station on {LOOPBACK}:{port}", flush=True)
        print("Watch the read-only viewer or click in the controller window. "
              "Close the Task station window to end the demo.", flush=True)
        show_agent(command("session", "agent", port), deadline, smoke)

        if smoke and any(client.poll() is not None for _, client in clients):
            raise RuntimeError("A replica stopped before the demo completed.")
        while host.poll() is None:
            for name, client in clients:
                if client.poll() not in (None, 0):
                    raise RuntimeError(f"{name} exited {client.returncode}.")
            remaining = time_left(deadline, 0.2)
            if not remaining:
                raise RuntimeError("The host did not stop in time.")
            try:
                host.wait(timeout=remaining)
            except subprocess.TimeoutExpired:
                pass
        if host.returncode:
            raise RuntimeError(f"The host exited {host.returncode}.")
        end = min(deadline, monotonic() + 6)
        for name, client in clients:
            if client.wait(timeout=time_left(end, 6)):
                raise RuntimeError(f"{name} exited {client.returncode}.")
        print("Task station and replicas closed cleanly.", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, help="path to the built task station")
    parser.add_argument("--smoke", action="store_true",
                        help="exercise the demo and close it automatically")
    args = parser.parse_args()
    executable = (args.exe or executable_path()).resolve()
    if not executable.is_file():
        parser.error(f"Cannot find {executable}. Pass --exe with a built task station.")

    def interrupt(_signum, _frame):
        raise KeyboardInterrupt

    signal.signal(signal.SIGINT, interrupt)
    signal.signal(signal.SIGTERM, interrupt)
    try:
        demo(executable, args.smoke)
        return 0
    except KeyboardInterrupt:
        print("Demo interrupted.", file=sys.stderr)
        return 130
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        print(f"Demo failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
