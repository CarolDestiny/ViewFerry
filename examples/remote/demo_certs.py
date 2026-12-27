# SPDX-License-Identifier: Apache-2.0
"""Generate a short-lived, disposable PKI for the ViewFerry sample."""

import argparse
import ipaddress
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def openssl_path():
    executable = shutil.which("openssl")
    if executable:
        return executable
    if os.name == "nt":
        git = Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "Git"
        for folder in ("mingw64", "usr"):
            candidate = git / folder / "bin" / "openssl.exe"
            if candidate.is_file():
                return str(candidate)
    raise SystemExit("Put the OpenSSL 3 command line tool on PATH.")


def generate(directory, address, openssl, test_fixtures=False):
    """Use a new directory so an existing certificate is never replaced."""
    directory.mkdir(parents=True, mode=0o700)
    with tempfile.TemporaryDirectory(dir=directory) as scratch:
        tmp = Path(scratch)
        issued = tmp / "issued"
        issued.mkdir(mode=0o700)
        config = tmp / "request.cnf"
        config.write_text("[req]\ndistinguished_name=dn\n[dn]\n", encoding="ascii")

        def run(*args):
            completed = subprocess.run(
                [openssl, *map(str, args)], cwd=issued, stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30,
            )
            if completed.returncode:
                raise RuntimeError(completed.stderr.decode(errors="replace"))

        def request(name, key, *args):
            run("req", "-config", config, "-new", "-newkey", "ec",
                "-pkeyopt", "ec_paramgen_curve:prime256v1", "-noenc",
                "-keyout", key, "-subj", "/CN=ViewFerry-demo-" + name, *args)

        for ca in ("ca", "untrusted"):
            request(ca, tmp / (ca + ".key"), "-x509", "-days", "2",
                    "-addext", "basicConstraints=critical,CA:TRUE,pathlen:0",
                    "-addext", "keyUsage=critical,keyCertSign,cRLSign",
                    "-addext", "subjectKeyIdentifier=hash",
                    "-out", tmp / (ca + ".pem"))
        shutil.copyfile(tmp / "ca.pem", issued / "ca.pem")

        clients = ("viewer", "controller", "agent")
        names = ("server",) + clients
        if test_fixtures:
            names += ("guest", "rogue")
        for serial, name in enumerate(names, 1):
            ca = "untrusted" if name == "rogue" else "ca"
            csr = tmp / (name + ".csr")
            request(name, name + ".key", "-out", csr)
            extensions = tmp / "leaf.cnf"
            purpose = "serverAuth" if name == "server" else "clientAuth"
            san = f"subjectAltName=IP:{address}\n" if name == "server" else ""
            extensions.write_text(
                "basicConstraints=critical,CA:FALSE\n"
                "keyUsage=critical,digitalSignature\n"
                f"extendedKeyUsage={purpose}\n"
                "subjectKeyIdentifier=hash\nauthorityKeyIdentifier=keyid\n" + san,
                encoding="ascii",
            )
            run("x509", "-req", "-days", "2", "-in", csr,
                "-CA", tmp / (ca + ".pem"), "-CAkey", tmp / (ca + ".key"),
                "-set_serial", serial, "-extfile", extensions, "-out", name + ".pem")


        if test_fixtures:
            for path in issued.iterdir():
                shutil.copy(path, directory / path.name)
            return

        host = directory / "host"
        host.mkdir(mode=0o700)
        for name in ("ca.pem", "server.pem", "server.key"):
            shutil.copy(issued / name, host / name)
        for role in clients:
            client = directory / role
            client.mkdir(mode=0o700)
            for name in ("ca.pem", role + ".pem", role + ".key"):
                shutil.copy(issued / name, client / name)
            shutil.copy(issued / (role + ".pem"), host / (role + ".pem"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="new private demo directory")
    parser.add_argument("--address", type=ipaddress.IPv4Address, default="127.0.0.1")
    parser.add_argument("--openssl", help="OpenSSL 3 executable")
    parser.add_argument("--test-fixtures", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.address.is_unspecified or args.address.is_multicast:
        parser.error("Specify the server's unicast IPv4 address.")
    try:
        generate(args.directory.resolve(), args.address,
                 args.openssl or openssl_path(), args.test_fixtures)
    except FileExistsError:
        parser.error("Choose a new directory. Existing credentials were left intact.")
    print("Two-day demo certificates created. Keep the private keys separate.")


if __name__ == "__main__":
    main()
