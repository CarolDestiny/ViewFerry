# Windows isolated desktop launcher

**English** · [简体中文](zh/README.md)

`isolated_ctest.exe` runs a Windows command on a newly created desktop that
is separate from the system input desktop. It sets standard input to `NUL`,
writes both output streams to a log, and returns the command's exit code.
It leaves the system input desktop and mouse and keyboard state alone.

## Build and run

Configure the standalone tool from the repository root. Use `cl` in an MSVC
developer shell or `g++` in a MinGW shell.

```powershell
cmake -S toolchain/isolated_ctest -B build/isolated-ctest -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl
cmake --build build/isolated-ctest
ctest --test-dir build/isolated-ctest --output-on-failure
```

Pass a log path, an absolute executable path, and that command's arguments.
This example uses the repository's `release` CTest preset.

```powershell
& .\build\isolated-ctest\isolated_ctest.exe build/isolated-ctest/ctest.log `
    (Get-Command ctest).Source --preset release --output-on-failure
Get-Content -LiteralPath build/isolated-ctest/ctest.log
```

The launcher checks that Windows actually attached it to the requested
private desktop before starting the command. A launch or isolation failure
returns 125. The smoke test starts CTest through the launcher, checks that a
test can create a hidden window on the private desktop, and verifies the
exit code of a failing child command.

Use CTest `TIMEOUT` properties or the `--timeout` option to bound tests. An
inactive desktop can produce different display and focus behavior. Run
pixel, physical input, and DPI checks on a suitable interactive test machine.
