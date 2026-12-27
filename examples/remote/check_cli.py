# SPDX-License-Identifier: Apache-2.0
"""Check an installed or source-built task station using private loopback."""

import json
from pathlib import Path
from queue import Empty, Queue
import subprocess
import sys
import tempfile
from threading import Thread


def require(condition, detail):
    if not condition:
        raise RuntimeError(detail)


def read_line(process):
    responses = Queue()
    Thread(target=lambda: responses.put(process.stdout.readline()), daemon=True).start()
    try:
        line = responses.get(timeout=10)
    except Empty:
        raise RuntimeError("Timed out waiting for station output") from None
    require(line, f"Missing JSON response from {process.args[1]}")
    return json.loads(line)


def run(executable, directory):
    generator = Path(__file__).with_name("demo_certs.py")
    subprocess.run([sys.executable, generator, directory], check=True, timeout=15)
    for identity in ("host", "viewer", "controller", "agent"):
        keys = [p.name for p in (directory / identity).glob("*.key")]
        expected = "server" if identity == "host" else identity
        require(keys == [expected + ".key"], "Incorrect distribution of private keys")
    host = subprocess.Popen(
        [executable, "host", "--dir", directory / "host", "--allow-actions",
         "--port", "0", "--seconds", "6", "--headless"],
        stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
    )
    try:
        hello = read_line(host)
        require(hello["status"] == "listening", hello)
        port = str(hello["port"])

        def call(role, commands):
            response = subprocess.run(
                [executable, "session", "--dir", directory / role,
                 "--identity", role, "--port", port],
                input=("\n".join(commands + ["quit"]) + "\n").encode(),
                check=True, capture_output=True, timeout=12,
            )
            results = [json.loads(line) for line in response.stdout.splitlines()]
            require(len(results) == len(commands), results)
            return results

        results = call("agent", ["query", "complete", "reset", "complete", "test", "query"])
        require([r["status"] for r in results] ==
                ["snapshot", "applied", "denied", "applied", "invalid", "snapshot"], results)
        require(results[1]["sequence"] < results[3]["sequence"], results)
        require(len(results[0]["click_targets"]) == 1, results[0])
        require("2 completed    /    Agent" in str(results[-1]), results[-1])
        require("Host only" not in str(results), "Unshared label in query")
        viewer = call("viewer", ["complete", "query"])
        require(viewer[0]["status"] == "denied" and not viewer[1]["click_targets"], viewer)
        require(len(viewer[1]["controls"]) == 8, viewer)
        chart = [c["properties"] for c in viewer[1]["controls"]
                 if c["type"] == "view_ferry.activity.v1"]
        require(len(chart) == 1 and chart[0]["data.s2"] == "34:42", chart)
        require(call("controller", ["reset"])[0]["status"] == "applied", "reset failed")
        query = subprocess.run(
            [executable, "query", "--dir", directory / "agent", "--port", port],
            check=True, capture_output=True, timeout=10,
        )
        require(b"0 completed    /    Controller" in query.stdout, query.stdout)
        print("Verified split credentials, session input, roles, actions and chart samples.")
    finally:
        require(host.wait(timeout=15) == 0, "Station did not stop cleanly")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="ViewFerry CLI ") as name:
        run(str(Path(sys.argv[1]).resolve()), Path(name) / "test certificates")
