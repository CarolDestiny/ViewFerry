# SPDX-License-Identifier: Apache-2.0

from pathlib import Path
import subprocess
import sys
import tempfile


def main():
    script = Path(__file__).resolve().parents[1] / "remote" / "demo_certs.py"
    with tempfile.TemporaryDirectory(prefix="vf-remote-") as tmp:
        first = Path(tmp) / "demo"
        second = Path(tmp) / "mismatch"
        for path, ip in ((first, "127.0.0.1"), (second, "127.0.0.2")):
            subprocess.run(
                [sys.executable, script, path, "--address", ip, "--test-fixtures"],
                check=True, timeout=15,
            )
        return subprocess.run([sys.argv[1], first, second], timeout=40).returncode


if __name__ == "__main__":
    sys.exit(main())
