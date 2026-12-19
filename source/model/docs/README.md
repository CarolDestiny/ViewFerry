# Model module preparation

The `model` module is the next public seam for the control library. It will
define editable value and item models with revisioned changes and thread-safe
subscription lifetime.

The module is intentionally not part of the build yet. Its public interface
must be settled before a CMake target and headers are published. The planned
directory layout is kept ready for the next work unit.

## Planned interface

- Value models for text, numbers, booleans, ranges, and selected values
- Item models for combo boxes, lists, menus, and later tree or table controls
- Monotonic revisions and structured changes
- Explicit read and write capabilities
- Subscriptions that can be detached safely during concurrent mutation

The implementation must remain independent of Win32, Direct2D, and concrete
controls. See the [control library plan](../../../docs/plans/control_library.md)
for the accepted phase order and acceptance criteria.
