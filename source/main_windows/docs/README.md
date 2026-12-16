# MainWindows API

**English** · [简体中文](zh/README.md)

`view_ferry::MainWindows` represents a top-level window. **Only a forward declaration is available.** You can refer to the type in declarations. Creating, showing, and closing a window are still pending.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/main_windows.hpp>`](../include/view_ferry/main_windows.hpp) | `view_ferry` | [`ViewFerry::main_windows`](../CMakeLists.txt) |

## API index

| Category | API | Purpose |
| --- | --- | --- |
| Type | [`MainWindows`](#mainwindows) | Declare a pointer or reference to a top-level window |

## Usage notes

- Use `MainWindows*` for an optional borrowed pointer or `MainWindows&` for a required reference in a function declaration.
- The type is incomplete. Defining an object by value, accessing members, and evaluating `sizeof(MainWindows)` require the full class definition.

## API reference

### `MainWindows`

```cpp
namespace view_ferry {
    class MainWindows;
}  // namespace view_ferry
```

The declaration introduces a type name. Including the header creates no window or UI thread. The [design notes](../../../docs/design.md) describe the proposed threading and shutdown behavior.

## Example

```cpp
#include <view_ferry/main_windows.hpp>

struct WindowContext {
    view_ferry::MainWindows* window = nullptr;
};
```

A default-constructed `WindowContext` holds a null pointer. It can represent the absence of a window without requiring the full definition of `MainWindows`.
