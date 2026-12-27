# SPDX-License-Identifier: Apache-2.0
"""Package or verify a clean ViewFerry CMake installation."""

import argparse
from contextlib import contextmanager
from dataclasses import dataclass
import gzip
import hashlib
import os
from pathlib import Path
import re
import stat
import sys
import tarfile
import unicodedata
import zipfile
import zlib


CHUNK = 1024 * 1024
LICENSE = "share/licenses/ViewFerry/LICENSE"
NOTICE = "share/licenses/ViewFerry/NOTICE"
OPENSSL_LICENSE = "share/licenses/OpenSSL/LICENSE"
REMOTE_WINDOWS = {"view_ferry_remote.exe", "view_ferry_remote_demo.exe"}
CACHE_NAMES = set("""
.cache .git .hg .svn .pytest_cache .mypy_cache .ruff_cache __pycache__
cmakecache.txt cmakefiles build.ninja .ninja_deps .ninja_log compile_commands.json
install_manifest.txt ctesttestfile.cmake dartconfiguration.tcl testing
""".split())
SECRET_NAMES = set("""
.ssh .gnupg authorized_keys id_rsa id_dsa id_ecdsa id_ed25519
id_ecdsa_sk id_ed25519_sk credentials private_keys certs certificates
""".split())
SECRET_SUFFIXES = set("""
.key .pem .crt .cer .csr .der .pfx .p12 .pkcs8 .pkcs12 .jks .keystore
""".split())
WINDOWS_DEVICES = {
    "aux", "con", "nul", "prn", "conin$", "conout$",
    *(f"{kind}{digit}" for kind in ("com", "lpt") for digit in "123456789¹²³"),
}
CREDENTIAL_MARKERS = (
    b"PRIVATE KEY-----", b"-----BEGIN CERTIFICATE-----",
    b"-----BEGIN TRUSTED CERTIFICATE-----", b"-----BEGIN X509 CERTIFICATE-----",
    b"-----BEGIN CERTIFICATE REQUEST-----", b"openssh-key-v1\x00",
)
IMPORT_PATH = re.compile(
    r'\bIMPORTED_(?:LOCATION|IMPLIB)(?:_[A-Za-z0-9_]+)?\s+(?:"([^"]+)"|([^\s)]+))'
)


class PackageError(Exception):
    pass


@dataclass(frozen=True)
class Entry:
    path: Path
    stat: os.stat_result
    digest: str

    @property
    def mode(self):
        return 0o644 | (self.stat.st_mode & 0o111)


def name_key(name):
    return unicodedata.normalize("NFC", name).casefold()


def check_name(name, *, check_contents=True):
    name.encode("utf-8")
    for part in name.split("/"):
        if (part in ("", ".", "..") or part.endswith((".", " ")) or
                any(c in '<>:"\\|?*' or ord(c) < 32 or ord(c) == 127 for c in part) or
                part.split(".", 1)[0].casefold() in WINDOWS_DEVICES):
            raise PackageError(f"unsafe relative path: {name!r}")
        lower = part.casefold()
        if check_contents and lower in CACHE_NAMES:
            raise PackageError(f"build cache in installation: {name!r}")
        if check_contents and (lower in SECRET_NAMES or
                               Path(lower).suffix in SECRET_SUFFIXES):
            raise PackageError(f"credential material in installation: {name!r}")


def kind(metadata):
    if (stat.S_ISLNK(metadata.st_mode) or
            getattr(metadata, "st_file_attributes", 0) &
            getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400)):
        return "link"
    if stat.S_ISREG(metadata.st_mode):
        return "file"
    if stat.S_ISDIR(metadata.st_mode):
        return "directory"
    return "special"


def unchanged(first, second):
    def stamp(metadata):
        common = (metadata.st_dev, metadata.st_ino, metadata.st_size,
                  metadata.st_mtime_ns, stat.S_IFMT(metadata.st_mode))
        # Windows path lookups infer execute bits from the filename and
        # report creation time where fstat reports change time. Neither
        # field is comparable across those calls. Recheck the byte digest.
        if os.name == "nt":
            return common
        return common + (metadata.st_ctime_ns, metadata.st_mode)
    return stamp(first) == stamp(second)


@contextmanager
def checked_file(path, metadata):
    if kind(metadata) != "file":
        raise PackageError(f"expected a regular file: {path.name!r}")
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0)
    flags |= getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0)
    with os.fdopen(os.open(path, flags), "rb") as file:
        if not unchanged(metadata, os.fstat(file.fileno())):
            raise PackageError(f"file changed before read: {path.name!r}")
        yield file
        if not (unchanged(metadata, os.fstat(file.fileno())) and
                unchanged(metadata, path.lstat())):
            raise PackageError(f"file changed during read: {path.name!r}")


def digest_stream(file, *, inspect=False, copy_to=None):
    digest = hashlib.sha256()
    carry = b""
    width = max(map(len, CREDENTIAL_MARKERS)) - 1
    while True:
        data = file.read(CHUNK)
        if not data:
            return digest.hexdigest()
        digest.update(data)
        if copy_to is not None:
            copy_to.write(data)
        if inspect:
            block = carry + data
            if any(marker in block for marker in CREDENTIAL_MARKERS):
                raise PackageError("embedded certificate or private-key marker")
            carry = block[-width:]


def entry_for(path, metadata, name):
    with checked_file(path, metadata) as file:
        try:
            checksum = digest_stream(file, inspect=True)
        except PackageError as exc:
            raise PackageError(f"{name!r}: {exc}") from exc
    return Entry(path, metadata, checksum)


def inventory(prefix):
    if kind(prefix.lstat()) != "directory":
        raise PackageError("installation prefix must be an ordinary directory")
    files, directories, canonical = {}, set(), set()
    pending = [(prefix, "")]
    while pending:
        parent, base = pending.pop()
        with os.scandir(parent) as items:
            for item in items:
                name = f"{base}/{item.name}" if base else item.name
                check_name(name)
                key = name_key(name)
                if key in canonical:
                    raise PackageError(f"case or Unicode path collision: {name!r}")
                canonical.add(key)
                path = Path(item.path)
                # DirEntry.stat() on Windows can omit file and volume IDs.
                metadata = path.lstat() if os.name == "nt" else item.stat(follow_symlinks=False)
                if kind(metadata) == "directory":
                    directories.add(name)
                    pending.append((path, name))
                elif kind(metadata) == "file":
                    files[name] = entry_for(path, metadata, name)
                else:
                    raise PackageError(f"link, reparse point, or special file: {name!r}")
    return files, directories


def small_text(entry):
    with checked_file(entry.path, entry.stat) as file:
        if entry.stat.st_size > CHUNK:
            raise PackageError(f"oversized text metadata: {entry.path.name!r}")
        return file.read().decode("utf-8-sig")


def check_license(entry):
    text = small_text(entry)
    if not all(term in text for term in
               ("Apache License", "Version 2.0", "END OF TERMS AND CONDITIONS")):
        raise PackageError(f"expected Apache 2.0 license: {entry.path.name!r}")


def check_layout(files):
    def require(name):
        if name not in files or not files[name].stat.st_size:
            raise PackageError(f"missing or empty installed file: {name!r}")

    for name in (LICENSE, NOTICE, "include/view_ferry/control.hpp",
                 "include/view_ferry/main_windows.hpp"):
        require(name)
    check_license(files[LICENSE])
    if "ViewFerry" not in small_text(files[NOTICE]):
        raise PackageError("missing ViewFerry NOTICE text")
    configs = [name for name in files
               if name.endswith("/cmake/ViewFerry/ViewFerryConfig.cmake")]
    if len(configs) != 1:
        raise PackageError("expected one installed ViewFerryConfig.cmake")
    folder = configs[0].rsplit("/", 1)[0]
    for leaf in ("ViewFerryConfig.cmake", "ViewFerryConfigVersion.cmake",
                 "ViewFerryTargets.cmake"):
        require(f"{folder}/{leaf}")
    imports = set()
    for name, entry in files.items():
        if name.startswith(f"{folder}/ViewFerryTargets") and name.endswith(".cmake"):
            for quoted, bare in IMPORT_PATH.findall(small_text(entry)):
                prefix = "$" + "{_IMPORT_PREFIX}/"
                ref = quoted or bare
                if not ref.startswith(prefix):
                    raise PackageError(f"non-relocatable import in {name!r}")
                target = ref[len(prefix):]
                check_name(target)
                require(target)
                imports.add(target)
    if not imports:
        raise PackageError("no library locations in installed CMake exports")


def scan(prefix, license_path):
    files, directories = inventory(prefix)
    check_layout(files)
    if license_path is not None:
        mapping = {name_key(name): name for name in files.keys() | directories}
        for name in (OPENSSL_LICENSE, "share/licenses/OpenSSL"):
            existing = mapping.get(name_key(name))
            if existing and (name == OPENSSL_LICENSE or existing != name or
                             existing not in directories):
                raise PackageError("OpenSSL license destination already exists or conflicts")
        files[OPENSSL_LICENSE] = entry_for(
            license_path, license_path.lstat(), OPENSSL_LICENSE
        )
        directories.add("share/licenses/OpenSSL")
    if OPENSSL_LICENSE in files:
        check_license(files[OPENSSL_LICENSE])
    if (any(Path(name).name.casefold() in REMOTE_WINDOWS for name in files)
            and OPENSSL_LICENSE not in files):
        raise PackageError("the Windows remote example requires --openssl-license")
    return files, directories


class DigestReader:
    def __init__(self, file):
        self.file = file
        self.digest = hashlib.sha256()

    def read(self, size):
        data = self.file.read(size)
        self.digest.update(data)
        return data


def write_archive(output, fmt, files):
    if fmt == "zip":
        with zipfile.ZipFile(output, "w") as archive:
            for name, entry in sorted(files.items()):
                info = zipfile.ZipInfo(name)
                info.create_system = 3
                info.external_attr = (stat.S_IFREG | entry.mode) << 16
                info.file_size = entry.stat.st_size
                info.compress_type = zipfile.ZIP_DEFLATED
                with checked_file(entry.path, entry.stat) as source:
                    with archive.open(info, "w") as destination:
                        actual = digest_stream(source, copy_to=destination)
                if actual != entry.digest:
                    raise PackageError(f"content changed while packaging: {name!r}")
    else:
        with gzip.GzipFile(filename="", fileobj=output, mode="wb", mtime=0) as compressed:
            with tarfile.open(fileobj=compressed, mode="w", format=tarfile.PAX_FORMAT) as archive:
                for name, entry in sorted(files.items()):
                    info = tarfile.TarInfo(name)
                    info.mode = entry.mode
                    info.size = entry.stat.st_size
                    with checked_file(entry.path, entry.stat) as source:
                        reader = DigestReader(source)
                        archive.addfile(info, reader)
                    if reader.digest.hexdigest() != entry.digest:
                        raise PackageError(f"content changed while packaging: {name!r}")


def archive_format(name):
    if name.endswith(".zip"):
        return "zip"
    if name.endswith(".tar.gz"):
        return "tar.gz"
    raise PackageError("archive name must end with .zip or .tar.gz")


def sidecar(archive):
    return archive.with_name(archive.name + ".sha256")


def check_sidecar(archive, actual):
    checksum = sidecar(archive)
    with checked_file(checksum, checksum.lstat()) as file:
        if checksum.stat().st_size > 2048:
            raise PackageError("unexpected SHA-256 sidecar size")
        line = file.read(2048).decode("utf-8").rstrip("\r\n")
    match = re.fullmatch(r"([0-9A-Fa-f]{64}) [ *](.+)", line)
    if not match or match[2] != archive.name or match[1].lower() != actual:
        raise PackageError("SHA-256 sidecar does not match the archive")


def check_members(items, files, directories):
    seen = set()
    for name, directory, size, mode, reader in items:
        check_name(name)
        if name in seen:
            raise PackageError(f"duplicate archive path: {name!r}")
        seen.add(name)
        if directory:
            if size or name not in directories:
                raise PackageError(f"unexpected archive directory: {name!r}")
            continue
        entry = files.get(name)
        if entry is None:
            raise PackageError(f"unexpected archive file: {name!r}")
        if size != entry.stat.st_size:
            raise PackageError(f"archive size differs: {name!r}")
        if mode is not None and (mode & 0o7111) != (entry.mode & 0o111):
            raise PackageError(f"archive executable or special mode bits differ: {name!r}")
        with reader() as source:
            if digest_stream(source) != entry.digest:
                raise PackageError(f"archive content differs: {name!r}")
    missing = set(files) - seen
    if missing:
        raise PackageError(f"missing archive file: {min(missing)!r}")


def zip_members(archive):
    for entry in archive.infolist():
        mode = entry.external_attr >> 16 if entry.create_system == 3 else 0
        directory = entry.is_dir()
        name = entry.orig_filename[:-1] if directory else entry.orig_filename
        expected = stat.S_IFDIR if directory else stat.S_IFREG
        if (entry.flag_bits & 1 or entry.external_attr & 0x400 or
                stat.S_IFMT(mode) not in (0, expected)):
            raise PackageError(f"encrypted ZIP member, link, or special file: {name!r}")
        yield (name, directory, entry.file_size,
               mode if entry.create_system == 3 else None,
               lambda: archive.open(entry))


def tar_members(archive):
    for entry in archive:
        if (entry.type not in (tarfile.REGTYPE, tarfile.AREGTYPE, tarfile.DIRTYPE) or
                entry.sparse is not None):
            raise PackageError(f"tar link, sparse member, or special file: {entry.name!r}")
        yield (entry.name, entry.isdir(), entry.size, entry.mode,
               lambda: archive.extractfile(entry))


def verify(archive, fmt, files, directories):
    with checked_file(archive, archive.lstat()) as file:
        digest = digest_stream(file)
        check_sidecar(archive, digest)
        file.seek(0)
        if fmt == "zip":
            with zipfile.ZipFile(file) as reader:
                check_members(zip_members(reader), files, directories)
        else:
            with tarfile.open(fileobj=file, mode="r|gz") as reader:
                check_members(tar_members(reader), files, directories)
    return digest


def file_id(metadata):
    return metadata.st_dev, metadata.st_ino


def create(archive, fmt, files, directories):
    checksum = sidecar(archive)
    created = []
    try:
        with archive.open("x+b") as output:
            created.append((archive, file_id(os.fstat(output.fileno()))))
            with checksum.open("xb") as hash_file:
                created.append((checksum, file_id(os.fstat(hash_file.fileno()))))
                write_archive(output, fmt, files)
                output.flush()
                output.seek(0)
                digest = digest_stream(output)
                hash_file.write(f"{digest}  {archive.name}\n".encode("utf-8"))
        return verify(archive, fmt, files, directories)
    except BaseException:
        for path, inode in reversed(created):
            try:
                if file_id(path.lstat()) == inode:
                    path.unlink()
            except FileNotFoundError:
                pass
        raise


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=Path, help="a clean CMake installation")
    parser.add_argument("--output", type=Path, metavar="ARCHIVE",
                        help="new .zip or .tar.gz outside the prefix")
    parser.add_argument("--format", choices=("zip", "tar.gz"))
    parser.add_argument("--openssl-license", type=Path, metavar="FILE",
                        help="include the dependency's license in the archive only")
    parser.add_argument("--verify", type=Path, metavar="ARCHIVE",
                        help="compare an existing archive and its SHA-256 sidecar")
    args = parser.parse_args(argv)
    if args.verify is not None and (args.output is not None or args.format is not None):
        parser.error("--verify cannot be combined with --output or --format")
    try:
        files, directories = scan(args.prefix, args.openssl_license)
        archive = args.verify or args.output
        if archive is None:
            fmt = args.format or ("zip" if os.name == "nt" else "tar.gz")
            prefix = args.prefix.resolve()
            archive = prefix.parent / f"{prefix.name}.{fmt}"
        else:
            fmt = archive_format(archive.name)
        if args.format and fmt != args.format:
            raise PackageError("--format must match the output extension")
        check_name(archive.name, check_contents=False)
        if args.verify is None:
            if archive.resolve().is_relative_to(args.prefix.resolve()):
                raise PackageError("archive output must be outside the installation")
            digest = create(archive, fmt, files, directories)
            print(f"Created {archive.name} with {len(files)} files. SHA-256 {digest}")
        else:
            digest = verify(archive, fmt, files, directories)
            print(f"Verified {archive.name} with {len(files)} files. SHA-256 {digest}")
        return 0
    except (PackageError, OSError, EOFError, UnicodeError, RuntimeError,
            zipfile.BadZipFile, tarfile.TarError, zlib.error) as exc:
        print(f"package_sdk: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
