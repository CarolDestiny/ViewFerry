# Window themes

**English** · [简体中文](zh/theme.md)

The [Theme value](../include/view_ferry/theme.hpp) lives on a
[MainWindows](../../main_windows/docs/README.md). New children inherit it
at attachment. A change updates the current window's descendants, invalidates
cached brushes and text metrics, then arranges the tree before returning.
Painting follows through ordinary invalidation. Other windows keep their own
resources.

```cpp
#include <view_ferry/main_windows.hpp>

view_ferry::ErrorCode apply_preferences(view_ferry::MainWindows& window) noexcept {
    auto theme = view_ferry::dark_theme();
    theme.accent = 0x89BCFF;
    theme.font_size = 16.0f;
    theme.spacing = 10;
    theme.transition_ms = 0;
    return window.set_theme(theme);
}
```

| Resource | Contract |
| --- | --- |
| Colors | Opaque sRGB values in `0xRRGGBB`. Use `background` for the client, `surface` for fields, `text` and `muted` for content, and `border` for outlines. |
| Interaction | `accent`, `on_accent`, `track`, `selection`, `hover`, `pressed`, `focus`, `disabled`, `disabled_text` and `error` are semantic colors. |
| Font | `font_family` holds a nonempty, terminated wide string with up to 63 code units. `font_size` accepts 6–96 client units. |
| Geometry | `radius` accepts 0–128. `spacing` accepts 0–256 and supplies the default flow gap. Cover the largest font and padding in fixed-height items. |
| Hover | `transition_ms` accepts 0–2000. Zero selects immediate changes. The default is 120 ms. Hovering interactive controls uses a timer only while interpolating colors. |

`light_theme()` and `dark_theme()` return independent copies.
`valid_theme()` checks all fields. Invalid input leaves the active theme
unchanged. If a later layout fails, the new theme stays active and
`set_theme` reports the first layout error. Correct the constraint and call
`relayout()`. A successful call does not wait for a desktop frame.

Win32 default controls draw directly into their own Direct2D targets.
DirectWrite uses the same client units as layout and hit testing.
A DPI notification rebuilds device resources. The application owns its process
DPI policy. The native ComboBox popup follows Windows settings. A custom
`on_draw` implementation can read the theme and choose its own appearance.
