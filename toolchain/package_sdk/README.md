# Package an installed SDK

**English** · [简体中文](zh/README.md)

`package_sdk.py` uses Python 3.9 or newer and the standard library. Point it
at a clean [CMake install prefix](../../docs/quick_start.md). It checks the
installed CMake exports, ViewFerry license, notice and public headers.
It writes an archive and a `.sha256` file, then reopens the archive and checks
every file against the installation. No GUI runs and no files are published.

## Windows

```powershell
$sdk = Join-Path $PWD 'build\ViewFerry SDK'
$pack = 'toolchain/package_sdk/package_sdk.py'
python -B $pack $sdk --output build/ViewFerry.zip
python -B $pack $sdk --verify build/ViewFerry.zip
```

For a Windows build containing `view_ferry_remote.exe`, include the license for
the OpenSSL version linked into it. Either install the text as
`share/licenses/OpenSSL/LICENSE` or add `--openssl-license PATH` to both commands.
The latter includes a copy in the archive only. For a vcpkg installation this
is typically the `share/openssl/copyright` file in the selected triplet.
Ordinary local builds have no OpenSSL requirement.

## Linux

```bash
sdk="$PWD/build/ViewFerry X11 SDK"
pack=toolchain/package_sdk/package_sdk.py
python3 -B "$pack" "$sdk" --output build/ViewFerry.tar.gz
python3 -B "$pack" "$sdk" --verify build/ViewFerry.tar.gz
(cd build && sha256sum -c ViewFerry.tar.gz.sha256)
```

Use tar.gz for Linux. It preserves executable bits. GitHub Actions runs
the same pack and compare steps after installing to a relocated prefix.
Use `python3 -B toolchain/package_sdk/test_package_sdk.py` to run the
fixture tests without a GUI or an installed SDK.

## What is checked

- Relative member paths, regular files, duplicate names and ambiguous
  case or Unicode spellings. The archiver rejects links and reparse points.
- Build caches, common certificate and key file names, and embedded PEM
  markers. Start from a dedicated installation and inspect its contents
  before distributing it. The checks cover common packaging mistakes.
- Size and SHA-256 of every file, the member list, executable permissions,
  and the companion checksum. The checksum helps detect accidental changes.
- Both output files must be new, outside the install prefix. Without
  `--output`, the archive sits beside the prefix with the same base name.
  Extract each archive into a separate directory and set `CMAKE_PREFIX_PATH`
  to that directory. Its top level contains `include`, `lib` and `share`.
