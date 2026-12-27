# Observation viewer

**English** · [简体中文](zh/README.md)

Include `<view_ferry/observation_view.hpp>` and link
`ViewFerry::observation_view` to render a filtered observation tree in a
dedicated viewer window. On Windows and Linux X11, the viewer creates native
ViewFerry controls with its default theme. Call `construct()` once, `apply()` with
the current replica snapshot, and `show()` when the window is ready.
A single caller owns and uses the viewer. `set_position(x, y)` chooses a
local position. `set_size(width, height)` and `size(width, height)` set and
read the client dimensions. The host can include these dimensions in a
snapshot offer. See the [viewer program](../../../examples/read_only/viewer.cpp)
and [public header](../include/view_ferry/observation_view.hpp).

`capabilities()` reports 13 built-in types. Input remains disabled on all
form controls. Only explicitly authorized buttons can request a host action.

| Control types | Fields shown by the viewer |
| --- | --- |
| `label`, `button`, `text_edit` | Published text and label style. No editing history is kept. |
| `check_box`, `radio_button`, `toggle_switch` | Checked state and text where present. The host decides radio group behavior. |
| `combo_box` | Visible text and the editable flag. The viewer does not recreate the list from the reported count and index. |
| `progress_bar`, `slider` | Range and value. Sliders also support signed endpoints, orientation and step. |
| `status_bar`, `separator` | Text, progress and its visibility, or separator orientation. |
| `panel`, `toolbar` | Native container and its children at host-resolved coordinates. |

The [form test](../test/forms.cpp) uses a real filtered snapshot and checks
replay, redaction and rejected click requests. A viewer only knows the
published fields. A host should omit private controls or filter their text
before transmission. A hidden control can still carry published data.
A type without a built-in or registered renderer appears as a label with
its type name and preserves the attachment tree. The viewer uses the observed control position, size, visibility,
and supported value properties. The top-level window has its own title
and initial size. A registered [local painter](#register-a-local-painter)
can render shared fields. The viewer uses its own theme and never runs
the host application's callbacks.

`apply()` updates existing controls when their remote identity, type, and
parent remain stable. A change of source window or parent type replaces
the affected subtree. Missing fields use viewer defaults. For labels, the
viewer restores `title`, `heading`, `muted`, and `body`
from the `style` property using its local theme. Missing and unknown
style values resolve to the normal body style. A style-only change keeps
the label and its attached controls in place.
During a progress or slider range transition that temporarily inverts the endpoints,
the viewer uses the default range until both endpoints are valid.

Use an [ObservationReplica](../../observation/docs/README.md) to manage
revision continuity and pass it the transport's filtered snapshots and
changes. The viewer accepts finished snapshots and does not use revision
numbers to order them. Invalid control trees are rejected before changing
the visible controls. If memory allocation fails, construction and snapshot
updates return `OUT_OF_MEMORY`. Once native updates begin, a failure can
leave a partial update. The caller can retry with a fresh snapshot.
`rendered_snapshot()` inspects the viewer's own state and returns viewer-local
identities.

On platforms without a native backend, `construct()` reports
`WINDOW_CREATION_FAILED`.

## Host-authorized button requests

Construct a viewer with `construct_interactive(handler)` and call
`apply_interactive(snapshot, click_targets)`. Use unique source button IDs
from the snapshot. A root, duplicate, missing or non-button ID returns
`INVALID_ARGUMENT`. A viewer built with `construct()` returns `INVALID_STATE`.
Supply grants on each apply. An empty list or `apply(snapshot)` restores
read-only behavior. Hidden or disabled buttons and buttons with hidden or
disabled ancestors cannot be activated. Replaying state never calls the handler.

`ObservationClickHandler::on_click` receives an `ObservationClick` on the
viewer's UI thread. Copy `window`, `revision` and `identity` from that event
and queue the request to a worker. The fields identify the last applied
source snapshot. Keep the handler alive through destruction of the viewer.
Delivery pauses during native updates. Recover from a failed update by
applying a fresh snapshot successfully before continuing.

The list controls local input only. The host checks the authenticated
principal, grants, target and revision on each request.
[Tests](../test/click.cpp) cover passive fallback, source changes,
disabled ancestors and local clicks.

## Register a local painter

Call `register_painter(const std::string& type, ObservationPainter& painter) noexcept`
after construction with an empty tree. The viewer borrows the painter through
destruction. Its `draw(const ControlDrawEvent&, const SharedFields&) noexcept`
runs on the viewer UI thread. Both arguments are valid for this call only.
`event.origin` and `event.size` mark the damaged rectangle. Lay out
the full scene against `event.context.bounds()` even for a narrow repaint.
The painter receives only the control's `data.` fields with the prefix stripped.
The host publishes fields through [SharedControl](../../control/docs/shared_control.md).
Unknown types still use a placeholder. All executable drawing code comes from
the viewer. The host supplies data only.

`available_types(std::vector<std::string>& types) const noexcept` returns the
built-in and registered types for this viewer, preserving the output on failure.
`capabilities()` lists only built-ins. Both instance methods return `ErrorCode`.
They report `NOT_CONSTRUCTED` before construction or `OUT_OF_MEMORY` on allocation
failure. Registration reports `WINDOW_CLOSING` after closure and `INVALID_STATE`
with mounted controls. Type names use 1 to 63 printable ASCII characters excluding
spaces. The limit is 64 types including the built-ins. Invalid names, duplicates
and excess entries return `INVALID_ARGUMENT`. A registered type's malformed
or duplicate fields are rejected before the view is updated. Validate numeric
ranges in the painter and handle fields omitted by the sharing policy.

```cpp
#include <view_ferry/observation_view.hpp>

class Lamp final : public view_ferry::ObservationPainter {
public:
    void draw(const view_ferry::ControlDrawEvent& event,
              const view_ferry::SharedFields& fields) noexcept override {
        for (const auto& field : fields) {
            if (field.first == "power" && field.second == "on") {
                (void)event.context.fill_rect({0, 0, 12, 12}, {25, 145, 88, 255});
            }
        }
    }
};

int main() {
    Lamp lamp;
    view_ferry::ObservationView view;
    constexpr auto OK = view_ferry::ErrorCode::SUCCESS;
    return view.construct() == OK && view.register_painter("lamp", lamp) == OK
               ? 0
               : 1;
}
```
