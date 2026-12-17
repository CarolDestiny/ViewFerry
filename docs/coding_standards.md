# ViewFerry C++ coding standards

**English** · [简体中文](zh/coding_standards.md)

[Development and builds](CONTRIBUTING.md) · [Design](design.md) · [Formatting configuration](../.clang-format)

**Protect resource lifetimes and thread safety first.** Within those constraints, favor readable, maintainable code and expressive UI behavior and visuals. Optimize specific hot spots when measurements show a problem in actual use.

## Resources and object lifetimes

- Give each resource an RAII owner as soon as you acquire it. Locks, threads, native handles, COM interfaces, and event subscriptions all need a clear owner. Release acquired resources on construction failure, early return, and normal shutdown.
- Prefer value members and exclusive ownership. Use shared ownership when multiple parties genuinely need to extend an object's lifetime. Raw pointers and references express borrowing. Document how long each borrow remains valid. Copy or move data into cross-thread work, or retain ownership for the duration of the operation.
- Each type defines its own copy, move, and attachment semantics. Document the effect on ownership and outstanding references in that module's API reference.
- Release thread-affine resources on their owning thread. Before destruction starts, ensure callbacks can no longer access members that are about to expire. Derived members can disappear before the base destructor runs, so disconnecting callbacks there alone is too late.

## Error codes and `noexcept`

Declare ViewFerry library functions `noexcept`, including virtual functions and their overrides. Report recoverable failures through error codes. Callers must be able to handle a failed operation without catching an exception or consulting a log.

- **Synchronous calls.** Return the error code for that call. Document success, failure, and the state of any outputs. A query that can fail must distinguish a valid empty value from an error.
- **Cross-thread calls.** Carry the result with the request. Distinguish acceptance into the queue from successful execution. If closing the window cancels accepted work, deliver the cancellation code and release the waiter. A shared last-error variable cannot identify concurrent requests.
- **Construction and cleanup.** Put fallible work in an explicit operation or a factory that can report an error. Release partially acquired resources on failure. Destructors must not throw. Report actionable shutdown failures before destruction.
- **Implementation boundaries.** Audit allocations, thread startup, and calls into user code. Where exceptions are enabled, translate possible exceptions at the immediate call site before they cross a non-throwing boundary. With exceptions disabled, use operations that can report failure directly. Keep error reporting itself safe when memory is scarce.

An exception escaping a `noexcept` function [invokes `std::terminate`](https://eel.is/c++draft/except.terminate). An exception-free public contract and a library build with exceptions disabled are separate properties. Verify the latter before claiming support.

## Thread safety and shutdown

Document which threads may call each public operation, whether it blocks, what has completed when it returns, and what happens during shutdown. A module can document shared guarantees once for a group of operations.

| Situation | Required behavior |
|---|---|
| Multiple threads access a control | Prefer serializing changes on the owning UI thread. Identify the lock or synchronization mechanism that protects shared mutable state. Apply the same rules to reads. |
| A UI thread calls its own synchronous API | Enqueue the request for consistent behavior. Pump the owning message queue while waiting for its completion, and check that reentrant callbacks cannot observe a partial update. |
| Calling user code or waiting for another thread | Release internal mutexes first. Avoid circular waits between windows. Recheck the target's lifetime after a callback returns. |
| A window closes or a control detaches | Stop accepting new work. Complete or explicitly cancel every accepted synchronous request and wake its waiters. Stale requests must never reach a new control. |
| A worker exits | Assign responsibility for stopping and joining it. Prevent self-joins and background access to destroyed objects. |

For example, if a synchronous text update promises to apply the change before returning, an immediate read should see the new value in the absence of another write. Document screen presentation separately. Test normal completion, invocation from a callback, and an update racing with shutdown. Use explicit synchronization points to order tests. Fixed sleeps make timing unreliable.

## Group window messages by feature

Keep the public method definitions, request construction and submission, UI thread handlers, and result handling for a feature in one `.cpp` file. Several methods can share a message. Keep related reads and writes together. For example, `show()` and `hide()` share `SET_VISIBILITY`, while `is_visible()` uses `QUERY_VISIBILITY`. All three belong in the [visibility implementation](../source/main_windows/src/win32_d2d1/main_windows_visibility.cpp). Group creation and destruction together and keep closure separate.

Define `Impl` in a private backend header and declare message IDs in a separate header. Share the code for posting, waiting, and dispatching. Each case in the message loop delegates to a feature handler.

## Keep code and bilingual documentation aligned

- Follow the repository's C++ layout, naming, `noexcept`, and formatting rules in every module. Keep implementations split by responsibility; do not put unrelated public operations and handlers into one source file.
- Keep each English API guide and its Simplified Chinese counterpart aligned in section order, API coverage, signatures, defaults, errors, lifecycle and threading guarantees, and examples. Translate the prose naturally rather than duplicating English wording.
- Update API guides in both languages when a public header or observable behavior changes. Link related modules and tests with repository-relative links; remove obsolete claims and examples.
- Check formatting, bilingual documentation, relative links and relevant tests before committing. Use braces for branches and loop bodies in both source files and documentation examples.

## Two levels of declaration in public headers

Use the same reading order in every module's `include/` directory. Readers should see the names a header offers before they encounter individual members.

1. **Top-level declarations.** Inside the namespace, group the header's type declarations, aliases, constants, and free function declarations in dependency order. List all top-level names here.
2. **Type definitions.** After the namespace block, use fully qualified names to define the classes, structs, and enums that belong to this header. Order access sections as `public`, `protected`, and `private`, omitting empty sections. Declare nested types before expanding them in the same access section. Move a definition earlier when a use by value requires a complete type.

A forward-declaration-only header stops at the first level. Include other modules' public headers directly instead of redeclaring their types. Each public header should compile independently in C++11.

This `Panel` example illustrates naming and declaration order. See [control.hpp](../source/control/include/view_ferry/control.hpp) for an actual module.

```cpp
#ifndef VIEW_FERRY_PANEL_HPP_
#define VIEW_FERRY_PANEL_HPP_

namespace view_ferry {
    class Panel;
}  // namespace view_ferry

class view_ferry::Panel {
public:
    struct Size;

    Size measure() const noexcept;

    struct Size {
        int width;
        int height;
    };

private:
    static constexpr int DEFAULT_PADDING = 4;
    int padding_ = DEFAULT_PADDING;
};

#endif  // VIEW_FERRY_PANEL_HPP_
```

## Naming

| Kind | Convention | Examples |
|---|---|---|
| Namespaces, directories, and files | Lowercase words with underscores | `view_ferry`, `main_windows.hpp` |
| Classes, structs, enum types, aliases, and template type parameters | PascalCase | `Control`, `MainWindows`, `WindowId` |
| Functions, methods, and event callbacks | Lowercase words with underscores | `request_close()`, `on_click()` |
| Simple property accessors | Lowercase words with underscores, `set_` for setters | `text()`, `set_text()` |
| Parameters, local variables, and public struct fields | Lowercase words with underscores | `window_id`, `line_height` |
| Private data members | Lowercase words with underscores and one trailing underscore | `window_id_`, `is_closing_` |
| Compile-time constants and enumerators | Uppercase words with underscores | `DEFAULT_PADDING`, `FOCUS_LOST` |
| Project macros | Uppercase words with underscores and a project prefix | `VF_PROBE_LEVEL`, `VIEW_FERRY_CONTROL_HPP_` |

Constant naming takes precedence over member naming. A private `static constexpr` constant still uses `DEFAULT_PADDING`. Read-only values obtained at runtime follow ordinary variable naming, as in `const auto window_id = …`. Prefer typed `constexpr` constants where possible.

## Formatting and checks

Follow the [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html) for other conventions. Keep the project's `.hpp` and `.cpp` extensions, two-level declarations, and naming rules. The root [`.clang-format`](../.clang-format) defines formatting.

- Indent **four spaces** per level. Never use tabs. Indent inside namespaces and align access labels with the class declaration. Keep opening braces on the declaration or control statement line. Aim for 80 columns and let the formatter wrap long parameter lists.
- Use a unique include guard in each header. Include dependencies directly. Keep private platform headers and `using namespace` out of public headers.
- Write all code comments in English, including comments in build scripts and documentation examples. Explain constraints callers cannot infer, especially ownership, callback threads, blocking conditions, and error handling. Implementation comments should explain design decisions.

Run the following PowerShell commands from the repository root. Replace `--dry-run --Werror` with `-i` to apply formatting. Naming, declaration order, and threading behavior still need review.

```powershell
$files = (Get-ChildItem -LiteralPath source,toolchain -Recurse -File |
    Where-Object { $_.Extension -in '.cpp', '.hpp' }).FullName
clang-format --style=file --dry-run --Werror $files
```

## UI quality and performance

Check the interaction states affected by a control change, including hover, press, keyboard focus, disabled state, and text layout at different DPI settings. If performance needs work, reproduce the stall or resource issue, locate the hot spot, and compare measurements under the same workload and environment. Retest resource release, concurrent shutdown, and interaction behavior to preserve the existing safety guarantees.
