# Shared data in custom controls

**English** · [简体中文](zh/shared_control.md)

`view_ferry::SharedControl` extends [`Control`](README.md) with named string
fields. A custom control uses those fields in `on_draw_shared()`. The host
observes the field `peak` as `data.peak`. The existing
[observation policy](../../observation/docs/README.md) applies when the host
shares those properties.

Include [`<view_ferry/shared_control.hpp>`](../include/view_ferry/shared_control.hpp)
and link [`ViewFerry::control`](../CMakeLists.txt).

## API index

| API | Purpose |
| --- | --- |
| `SharedControl`, `SharedFields` | Custom control base and map from local names to UTF-8 values |
| `SHARED_FIELD_PREFIX`, `MAX_SHARED_FIELDS` | Observation prefix `"data."` and limit of 256 fields per control |
| `valid_shared_field()` | Validate a local field name and value |
| `set_field()`, `fields()` | Write a field or copy the current map |
| `on_draw_shared()` | Draw with an immutable snapshot |

## Usage notes

The map starts empty and can be read and written before attachment. On each
successful attachment, the window publishes the existing fields. A detached
control keeps its fields for the next attachment.

Detached reads and writes run synchronously under the control's lock. Attached
operations from application threads complete on the owning UI thread. A
callback on that thread may also use these operations. On Windows, a
synchronous call can dispatch further messages. During a detached measurement
callback, follow the [same-control reentry rules](README.md#measurement-and-theme).
During shutdown a pending call can fail with `WINDOW_CLOSING`. Keep the control
and the arguments alive until the call returns. Finish detachment or window
destruction and stop all callers before destroying the control.

## API reference

```cpp
bool valid_shared_field(const std::string& name,
                        const std::string& value) noexcept;
ErrorCode fields(SharedFields& result) const noexcept;
ErrorCode set_field(const std::string& name, const std::string& value) noexcept;
virtual void on_draw_shared(const ControlDrawEvent& event,
                            const SharedFields& fields) noexcept = 0;
```

`valid_shared_field()` accepts a local name of 1 to 63 ASCII bytes from
`[a-zA-Z0-9_.-]` and a valid UTF-8 value of at most 64 KiB without NUL bytes.
An empty value is valid and can create a new field. The local name is supplied
without the observation prefix.

`set_field()` is protected. It returns `INVALID_ARGUMENT` for invalid input or
an insertion beyond the field limit. Existing fields can be updated at the
limit. Repeating the same name and value returns `SUCCESS` without a new
observation revision. Allocation failures return `OUT_OF_MEMORY`. A failed
update preserves the preceding fields. After a change commits locally and to
the attached observation tree, the control requests a repaint. Repaint
scheduling is best effort and the field result reports the data commit. Use
[`invalidate()`](README.md#callbacks) to check a separate repaint request.
Transport size limits still apply when sharing the tree.

`fields()` copies the current map using local names. On failure it preserves
`result`. It can return `OUT_OF_MEMORY` if the copy fails or construction
could not allocate internal state.

`on_draw_shared()` receives the fields current when that draw starts. The
snapshot and drawing event are borrowed until the callback returns. If an
update commits during the callback, its new fields are available to the next
draw and to a subsequent `fields()` query.

## Example

Build this program with `ViewFerry::control` and `ViewFerry::main_windows`
on a platform with a native backend. It draws a level bar and publishes its
selected state as `data.peak`.

```cpp
#include <view_ferry/main_windows.hpp>
#include <view_ferry/shared_control.hpp>

using namespace view_ferry;

class Meter final : public SharedControl {
public:
    using SharedControl::set_field;

private:
    const char* on_observation_type() const noexcept override {
        return "example_meter";
    }

    void on_draw_shared(const ControlDrawEvent& event,
                        const SharedFields& fields) noexcept override {
        bool high = false;
        for (const auto& field : fields) {
            if (field.first == "peak") {
                high = field.second == "high";
            }
        }
        const int width = high ? event.size.width : event.size.width / 3;
        (void)event.context.fill_rect({0, 0, width, event.size.height},
                                      {45, 112, 213, 255});
    }
};

int main() {
    constexpr auto OK = ErrorCode::SUCCESS;
    Meter meter;
    MainWindows window;
    if (meter.set_field("peak", "high") != OK ||
        meter.set_position({16, 16}) != OK ||
        meter.set_size({128, 24}) != OK || window.construct() != OK ||
        window.attach(meter) != OK || window.show() != OK) {
        return 1;
    }
    return window.wait_closed() == OK && window.destruct() == OK ? 0 : 1;
}
```
