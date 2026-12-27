# Contributing to ViewFerry

**English** · [简体中文](zh/CONTRIBUTING.md)

[Project home](../README.md) · [Vision](vision.md) · [Design](design.md) · [Roadmap](plan.md) · [Work state](work_state.md)

This guide covers the repository layout, builds, and collaboration. Use lowercase directory names with underscores between words, such as `main_windows`.

Read the [coding standards](coding_standards.md) before writing C++. Use RAII for resources and define how cross-thread operations complete during normal use and shutdown. We use Google formatting with four-space indentation and organize public headers in two levels.

## Repository layout

```text
ViewFerry/
├── CMakeLists.txt
├── CMakePresets.json
├── docs/                            Project overview, design, roadmap, and standards
│   └── zh/                          Simplified Chinese pages and project README
├── toolchain/                       Compiler and system dependency checks
├── source/
│   ├── CMakeLists.txt               Module registration
│   ├── control/
│   │   ├── CMakeLists.txt
│   │   ├── include/view_ferry/control.hpp
│   │   ├── src/
│   │   ├── test/
│   │   └── docs/
│   ├── error/
│   │   ├── CMakeLists.txt
│   │   ├── include/view_ferry/error.hpp
│   │   ├── src/
│   │   ├── test/
│   │   └── docs/
│   └── main_windows/
│       ├── CMakeLists.txt
│       ├── include/view_ferry/main_windows.hpp
│       ├── src/win32_d2d1/
│       ├── test/
│       └── docs/
└── build/                           Local build artifacts
```

Each module owns its `CMakeLists.txt` and four directories.

| Directory | Contents | Example from main_windows |
|---|---|---|
| `include/` | Public headers under the shared `view_ferry/` include path | [Top-level window interface](../source/main_windows/include/view_ferry/main_windows.hpp) |
| `src/` | Source files, internal headers, and platform implementations | The Win32 window procedure and message loop belong in `src/win32_d2d1/` |
| `test/` | Unit tests and compile checks | [Standalone public header check](../source/main_windows/test/public_header.cpp) |
| `docs/` | Public documentation, API behavior, and examples | [Window module guide](../source/main_windows/docs/README.md) |

Access other modules through their public headers. Cross-platform guarantees cover the behavior of the top-level interfaces. Each platform can choose how to handle messages, native handles, and graphics resources. Keeping the window system separate from rendering lets multiple renderers reuse the Win32 message loop.

Use a module's `docs/` to explain how to use a control. Use the repository's `docs/` for project-wide topics such as the threading model and interactions between modules.

## Documentation and language

English is the default. The project home pages are `README.md` in English and `docs/zh/README.md` in Simplified Chinese. For other pages, keep the same filename in both languages. Place the English page in the project or module's `docs/` directory and its Chinese counterpart in the corresponding `docs/zh/` directory.

Put a language switch below each page title. Link to pages in the current language wherever available. Update both versions when changing public APIs, examples, commands, or roadmap status. Write comments in English in source files, build scripts, and documentation examples.

### Module API reference

Use [ErrorCode](../source/error/docs/README.md) as an example of a shared result type, [Control](../source/control/docs/README.md) as an example of a defined type, and [MainWindows](../source/main_windows/docs/README.md) for a forward declaration. Keep the English and Chinese pages in the same order.

| Section | What to include |
| --- | --- |
| Overview | Name the type or module, explain what works today, and link the public header and CMake target alongside the namespace. |
| API index | Group public names by category. Link each name to its entry and summarize its purpose in one line. |
| Usage notes | State the shared rules for ownership, valid lifetimes, calling threads, blocking, and shutdown where applicable. |
| API reference | Show declarations from the public header, including `noexcept`. Document parameters, valid ranges, success, side effects, error codes, and cancellation as applicable. State what happens to output arguments on failure. |
| Example | Give a small, compilable C++ example. Explain what the caller can observe. |

Link to the design notes for planned behavior. Keep the index limited to declarations that exist. Omit empty parameter tables, unused sections, and repeated links back to the index.

## Adding a module

1. Create the module under `source/` with the four directories above. Add its directory name to `view_ferry_modules` in [source/CMakeLists.txt](../source/CMakeLists.txt). The list registers the subdirectory and installs the `view_ferry_<module>` target as `ViewFerry::<module>`.
2. Define targets, files, dependencies, platform selection, and tests in the module's own `CMakeLists.txt`. Each module chooses its target type and build strategy. Avoid a shared project-wide `.cmake` template.
3. Export only the module's `include/` directory and dependencies its consumers need. Keep `src/` paths, implementation flags, and internal dependencies private.
4. Test the public interface in `test/` and document usage and limitations in `docs/`. Enable module tests with `BUILD_TESTING` in standalone builds. The root [toolchain/](../toolchain/) directory checks the build environment across modules.

## Getting started on Windows

Install Git, CMake 3.21 or later, Ninja, and a C++ toolchain with Win32 and Direct2D development files. The internal toolchain check uses C++20 `std::jthread`. With MSVC, open a Visual Studio developer shell.

Run these commands from the repository root.

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

These commands configure, build, and run the checks. Replace `debug` with `release` in all three commands for a release build. The `build/debug` and `build/release` directories contain `compile_commands.json`.

The build compiles each public header separately, checking that you can derive a control and refer to the declared window type. These checks run at compile time. CTest should then report the toolchain tests and the `main_windows.lifecycle` runtime test. The `view_ferry_main_windows_demo` target is available for an interactive window run.

### Getting started on Linux or WSL

The `linux-debug` and `linux-release` presets use the host compiler and build
the portable modules. The unsupported `MainWindows` backend is compiled and
checked by `main_windows.unsupported`.

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug
```

Use `x11-debug` or `x11-release` to build the desktop backend in its own
directory. Run input tests on a private display. See the
[X11 setup](../source/main_windows/docs/linux_x11.md). Desktop packages
can be [archived and checked](../toolchain/package_sdk/README.md) after installation.

These presets must run in a Linux or WSL shell. They do not turn a Windows
compiler into a non-Windows target.

### Checking the installed package

Use the [Windows quick start](quick_start.md) to create an install prefix
in `$sdk`. From the repository root, configure the [independent consumer](../toolchain/installed_consumer/)
with the same toolchain and configuration.

```powershell
cmake -S toolchain/installed_consumer -B build/consumer -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$sdk" -DVIEW_FERRY_CONSUMER_CHECK_HEADERS=ON
cmake --build build/consumer
ctest --test-dir build/consumer --no-tests=error --output-on-failure
```

The window consumer links `ViewFerry::main_windows` and `ViewFerry::button`.
On Windows it attaches a button to a hidden window, updates its text and tears
down the window. The [custom model consumer](../toolchain/installed_consumer/custom_model.cpp)
links `ViewFerry::binding` and `ViewFerry::list_view`. It tests ordered delivery,
self-cancellation and an editable row. The header option compiles every installed header separately
in both language modes. The [Windows package job](../.github/workflows/package.yml)
also moves the prefix and rebuilds the installed examples.

### Embedding the source tree

Assume the checkout is in `vendor/ViewFerry` and the parent project already defines an executable called `app`. Link the modules you need.

```cmake
add_subdirectory(vendor/ViewFerry)
target_link_libraries(app PRIVATE ViewFerry::control ViewFerry::main_windows)
```

```cpp
#include <view_ferry/control.hpp>
#include <view_ferry/main_windows.hpp>
```

An embedded build excludes examples, module tests and toolchain checks. It
contributes no install rules by default. Set `VIEW_FERRY_INSTALL=ON` before
adding the subdirectory if the host project also distributes ViewFerry.

On Windows, ViewFerry builds static libraries under either host setting for
`BUILD_SHARED_LIBS`. The host's own targets continue to use its setting.

### Switching toolchains

Presets leave the compiler and local paths configurable. Use one toolchain per build directory. To try Clang, run the following in a shell where LLVM-MinGW is available.

```powershell
cmake --preset debug -B build/clang-debug -DCMAKE_CXX_COMPILER=clang++
cmake --build build/clang-debug
ctest --test-dir build/clang-debug --output-on-failure --no-tests=error
```

For GCC, use `build/gcc-debug` and `g++`. For MSVC, use `build/msvc-debug` and `cl`. Make sure the runtime libraries remain available when you open a new shell. Store personal paths in a local `CMakeUserPresets.json`.

## Choosing a C++ standard

**Compatibility goal** — Existing C++11 and C++17 applications should keep their language modes. The initial public headers target C++11. Implementation targets can use newer standards as needed. Their minimum version remains open.

- Set language features, dependencies, and options per target. Mark implementation-only features `PRIVATE`. Leave the parent project's global compiler settings alone. See [CMake compile features](https://cmake.org/cmake/help/latest/manual/cmake-compile-features.7.html).
- Callers compile templates, inline definitions, includes, and signatures in public headers. Private compiler flags cannot make C++20-only types in those headers usable by a C++11 caller.
- The [toolchain checks](../toolchain/) model this arrangement with a separate static library. GCC and LLVM-MinGW test C++11 and C++17 callers. [MSVC lacks a strict C++11 mode](https://learn.microsoft.com/en-us/cpp/build/reference/std-specify-language-standard-version?view=msvc-170), so it tests C++14 and C++17. The tests verify the actual language mode to catch silent upgrades by dependencies.
- Retest the oldest supported mode after public API changes. Run both the source-tree tests and the independent consumer after changing dependencies.

These checks cover mixed language modes within a single toolchain. Compiler age, language mode, and binary compatibility across compilers are separate concerns. [Standard library ABI settings](https://gcc.gnu.org/onlinedocs/libstdc++/manual/using_dual_abi.html) also affect linking. ViewFerry makes no cross-toolchain binary compatibility guarantee.

## Collaboration

The [work state](work_state.md) page is the recovery point for continuous development. Keep its English and Chinese versions aligned. Each focused work unit records one next item, the branch and commit it started from, the checks it ran, and known limitations before the conversation is compressed.

1. **Before coding**, choose one observable behavior from the roadmap and describe how to reproduce or verify it. Record new ideas in the design notes and distinguish decisions from options.
2. **During development**, keep each change focused on one behavior. Explain visible changes and failure paths involving threads, ownership, shutdown, or compatibility. Avoid unrelated formatting changes.
3. **Before submitting**, check formatting, resource lifetimes, and concurrency against the [coding standards](coding_standards.md). Run the relevant presets from the repository root. Update examples and compatibility checks for API changes. Include the environment, workload, and measurements for performance claims.
4. **For review**, explain the goal, verification commands, results, and gaps. Provide reproducible steps for visible interactions. Mark roadmap items complete only after verifying the acceptance criteria.
