# ProgressBar API

**English** · [简体中文](zh/README.md)

`view_ferry::ProgressBar` is a `Control` child window that displays a bounded
numeric value. The default range is 0 through 100. Values written outside the
range are clamped to the nearest endpoint.

| Header | Namespace | CMake target |
| --- | --- | --- |
| [`<view_ferry/progress_bar.hpp>`](../include/view_ferry/progress_bar.hpp) | `view_ferry` | `ViewFerry::progress_bar` |

## API

```cpp
ErrorCode set_range(unsigned int minimum, unsigned int maximum) noexcept;
ErrorCode range(unsigned int& minimum, unsigned int& maximum) const noexcept;
ErrorCode set_value(unsigned int value) noexcept;
ErrorCode value(unsigned int& result) const noexcept;
```

`set_range()` rejects a range where `minimum >= maximum` and preserves the
previous range. When a valid range is accepted, the current value is clamped
to it. `set_value()` also clamps its input. All operations work before
attachment and can be called from application worker threads. After
attachment, the request is synchronously executed on the owning UI thread by
the normal `Control` queue.

The control publishes `minimum`, `maximum`, and `value` properties through the
observation host. A range update publishes the range and the resulting value.

## Rendering

The Win32 backend draws a rounded light track and a blue rounded fill with
Direct2D. The public header contains no Win32 or Direct2D types. The value and
range state remain available when the control is detached or when a backend is
not supported.

## Verification

`test/value.cpp` covers the default range, range changes, clamping, invalid
ranges, and detached operation. On Windows, `test/lifecycle.cpp` covers
attachment, UI-thread requests, and clean detachment.
