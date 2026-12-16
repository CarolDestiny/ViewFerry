# Control API

**English** · [简体中文](zh/README.md)

`view_ferry::Control` is the common base class for custom controls. You can derive a type and manage its lifetime through a base pointer. Rendering, input handling, and window attachment are still pending.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/control.hpp>`](../include/view_ferry/control.hpp) | `view_ferry` | [`ViewFerry::control`](../CMakeLists.txt) |

## API index

| Category | API | Purpose |
| --- | --- | --- |
| Type | [`Control`](#control) | Provide a common base for derived controls |
| Lifetime | [`~Control()`](#destruction) | Run the derived destructor when deleting through a base pointer |

## Usage notes

- The application chooses how to own the control. Store it as a member or use an owning pointer. Passing a reference to another object leaves ownership unchanged.
- Before destroying a control, ensure that no other thread or callback can still access it. The base class provides no synchronization or callback cancellation.

## API reference

### `Control`

Use public inheritance so callers can refer to a custom control through `Control&` or `Control*`.

```cpp
namespace view_ferry {
    class Control;
}  // namespace view_ferry

class view_ferry::Control {
public:
    virtual ~Control() noexcept = default;
};
```

### Destruction

The public virtual destructor lets an owner such as `std::unique_ptr<Control>` destroy a derived object correctly. Stop callbacks before destroying any derived members they access. By the time the base destructor runs, those members are already gone.

The destructor is `noexcept`. Derived destructors must also complete without throwing. If an application needs to observe a cleanup failure, report it through an explicit operation before destruction.

## Example

```cpp
#include <cstdio>
#include <memory>
#include <view_ferry/control.hpp>

class Button final : public view_ferry::Control {
public:
    ~Button() noexcept override { std::puts("Button destroyed"); }
};

int main() {
    std::unique_ptr<view_ferry::Control> button(new Button);
    return 0;
}
```

When `button` leaves scope, the console prints `Button destroyed` once. The derived destructor runs even though the smart pointer holds a base pointer. This example opens no window.
