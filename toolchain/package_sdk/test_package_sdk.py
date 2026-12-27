# SPDX-License-Identifier: Apache-2.0
"""Exercise the SDK packager against a small, isolated installation."""

import hashlib
import io
import os
from pathlib import Path
import stat
import tarfile
import tempfile
import unittest
import zipfile

import package_sdk as sdk


class Packages(unittest.TestCase):
    def setUp(self):
        workspace = tempfile.TemporaryDirectory(prefix="vf-pack-")
        self.addCleanup(workspace.cleanup)
        self.root = Path(workspace.name)
        self.prefix = self.root / "ViewFerry 试用"
        source = Path(__file__).resolve().parents[2]
        for name in (sdk.LICENSE, sdk.NOTICE):
            self.put(name, (source / Path(name).name).read_bytes())
        self.put("include/view_ferry/main_windows.hpp")
        self.put("include/view_ferry/control.hpp")
        self.put("lib/view_ferry_control.a")
        self.program = self.put("bin/view_ferry_button_demo")
        self.program.chmod(0o755)
        cmake = "lib/cmake/ViewFerry/"
        for name in ("ViewFerryConfig", "ViewFerryConfigVersion", "ViewFerryTargets"):
            self.put(cmake + name + ".cmake")
        self.location = self.put(
            cmake + "ViewFerryTargets-release.cmake",
            b'IMPORTED_LOCATION_RELEASE "$' + b'{_IMPORT_PREFIX}/lib/view_ferry_control.a"\n',
        )

    def put(self, name, contents=b"sample\n"):
        file = self.prefix / name
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(contents)
        return file

    def package(self, name, license_file=None):
        files, folders = sdk.scan(self.prefix, license_file)
        output = self.root / name
        digest = sdk.create(output, sdk.archive_format(name), files, folders)
        self.assertEqual(hashlib.sha256(output.read_bytes()).hexdigest(), digest)
        self.assertEqual(sdk.verify(output, sdk.archive_format(name), files, folders), digest)
        return output

    def test_stable_archive_and_executable_mode(self):
        for suffix in (".zip", ".tar.gz"):
            with self.subTest(suffix=suffix):
                first = self.package("中文 SDK" + suffix)
                second = self.package("second" + suffix)
                self.assertEqual(first.read_bytes(), second.read_bytes())
                if os.name != "nt":
                    if suffix == ".zip":
                        with zipfile.ZipFile(first) as archive:
                            info = archive.getinfo("bin/view_ferry_button_demo")
                            mode = info.external_attr >> 16
                    else:
                        with tarfile.open(first) as archive:
                            mode = archive.getmember("bin/view_ferry_button_demo").mode
                    self.assertEqual(mode & stat.S_IXUSR, stat.S_IXUSR)

    def test_relocatable_exports_reference_installed_libraries(self):
        self.location.write_text('IMPORTED_LOCATION "/build/lib/library.a"', encoding="utf-8")
        with self.assertRaisesRegex(sdk.PackageError, "non-relocatable"):
            sdk.scan(self.prefix, None)
        self.location.write_text('IMPORTED_LOCATION "$' + '{_IMPORT_PREFIX}/lib/missing.a"',
                                 encoding="utf-8")
        with self.assertRaisesRegex(sdk.PackageError, "missing"):
            sdk.scan(self.prefix, None)
        self.location.write_text("# empty", encoding="utf-8")
        with self.assertRaisesRegex(sdk.PackageError, "no library"):
            sdk.scan(self.prefix, None)

    def test_invalid_tree_content(self):
        for name in ("share/stale.key", "bin/old.CRT", "bin/CMakeCache.txt",
                     "share/__pycache__/old.pyc", "share/nul.txt", "lib/../bad",
                     "/rooted", "win\\backslash", "root//missing", "D:/somewhere"):
            with self.subTest(name=name), self.assertRaises(sdk.PackageError):
                sdk.check_name(name)
        self.put("include/old.txt",
                 b"X" * (sdk.CHUNK - 3) + b"-----BEGIN CERTIFICATE-----\n")
        with self.assertRaisesRegex(sdk.PackageError, "embedded"):
            sdk.scan(self.prefix, None)

    def test_redistributed_openssl_license(self):
        self.put("bin/view_ferry_remote.exe")
        with self.assertRaisesRegex(sdk.PackageError, "openssl-license"):
            sdk.scan(self.prefix, None)
        fixture = self.prefix / sdk.LICENSE
        output = self.package("license.zip", fixture)
        with zipfile.ZipFile(output) as archive:
            self.assertEqual(archive.read(sdk.OPENSSL_LICENSE), fixture.read_bytes())
        self.assertFalse((self.prefix / sdk.OPENSSL_LICENSE).exists())

    def test_never_overwrite_existing_outputs(self):
        target = self.root / "already.zip"
        checksum = sdk.sidecar(target)
        checksum.write_bytes(b"preserve me")
        with self.assertRaises(FileExistsError):
            self.package(target.name)
        self.assertFalse(target.exists())
        self.assertEqual(checksum.read_bytes(), b"preserve me")
        target.write_bytes(b"preserve me too")
        with self.assertRaises(FileExistsError):
            self.package(target.name)
        self.assertEqual(target.read_bytes(), b"preserve me too")

    def test_checksum_and_member_verification_are_independent(self):
        output = self.package("verify.zip")
        files, folders = sdk.scan(self.prefix, None)
        sdk.sidecar(output).write_bytes(b"wrong\n")
        with self.assertRaisesRegex(sdk.PackageError, "sidecar"):
            sdk.verify(output, "zip", files, folders)
        with zipfile.ZipFile(output, "a") as archive:
            archive.writestr("extra.txt", b"extra")
        digest = hashlib.sha256(output.read_bytes()).hexdigest()
        sdk.sidecar(output).write_bytes((digest + "  verify.zip\n").encode("ascii"))
        with self.assertRaisesRegex(sdk.PackageError, "unexpected"):
            sdk.verify(output, "zip", files, folders)

    def test_change_between_scan_and_pack(self):
        files, folders = sdk.scan(self.prefix, None)
        self.program.write_bytes(b"recompiled\n")
        target = self.root / "new.tar.gz"
        with self.assertRaisesRegex(sdk.PackageError, "changed"):
            sdk.create(target, "tar.gz", files, folders)
        self.assertFalse(target.exists())
        self.assertFalse(sdk.sidecar(target).exists())

    def test_oversized_and_missing_members(self):
        files, folders = sdk.scan(self.prefix, None)
        member = "bin/view_ferry_button_demo"
        reader = lambda: io.BytesIO(self.program.read_bytes())
        with self.assertRaisesRegex(sdk.PackageError, "size differs"):
            sdk.check_members([(member, False, 3, None, reader)], files, folders)
        with self.assertRaisesRegex(sdk.PackageError, "missing"):
            sdk.check_members([], files, folders)
        with self.assertRaisesRegex(sdk.PackageError, "content differs"):
            sdk.check_members([(member, False, self.program.stat().st_size, None,
                                lambda: io.BytesIO(b"altered"))], files, folders)

    @unittest.skipIf(os.name == "nt", "Symlink creation can require developer mode")
    def test_links_and_ambiguous_names(self):
        link = self.prefix / "link"
        link.symlink_to(self.program)
        with self.assertRaisesRegex(sdk.PackageError, "link"):
            sdk.inventory(self.prefix)
        link.unlink()
        self.put("include/view_ferry/CONTROL.hpp")
        with self.assertRaisesRegex(sdk.PackageError, "collision"):
            sdk.inventory(self.prefix)


if __name__ == "__main__":
    unittest.main()
